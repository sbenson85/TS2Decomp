// Differential tests for cTSUISimEditorBase (src/ui/cTSUISimEditorBase.h, lane 261223p): the constructor, the destructor, the
// two functions that are not virtual, and every slot body of its own. The world is tests/ui_sim_editor_fixture.h.
//
// The class is abstract, so each side's object is completed by TestEditor, the smallest editor there can be: it has the
// scene's Sim and logs the calls that belong to a derived class. The original's object is made by the original constructor and
// gets a copy of the game's vtable whose pure slots are TestEditor's; ours is made by our constructor and gets TestEditor's
// vtable, which has ours for the rest. So the calls an editor makes on itself reach the same side's bodies. Each case runs
// twice: a function entered through its slot, and through its RVA or our hook's adapter.
//
// Narrowings:
//  - 0x753be3 and 0x753363 run after Init: 0x753c06 and 0x7533de read the CAS system it takes unchecked, and the dialogs start
//    their editor before they use it.
//  - 0x7542ce runs with a body part system when the Sim is a pet: 0x75430e reads it unchecked. Only the full editor, which has
//    that feature, edits pets.
//  - 0x753acd, 0x754e3d and 0x754f26 are given an outfit: 0x753ae0, 0x754e48 and 0x754f32 read it unchecked, and every caller
//    has one at hand.
//  - 0x7540f2, 0x753e62, 0x75403d, 0x754058, 0x754067, 0x754085, 0x754049, 0x75402e and 0x754076 (the getters of the look) run
//    with a Sim that has an outfit: 0x7540f9, 0x753e69, 0x754044, 0x75405f, 0x75406e, 0x75408c, 0x754050, 0x754035 and
//    0x75407d read GetOutfit's answer unchecked. A Sim is shown only once it has its outfit.
//  - 0x754836, 0x7550e1, 0x75528f, 0x755301, 0x755448, 0x755211, 0x755077 and 0x755386 (the setters of the look) and 0x755627
//    for a pet run with a Sim that has an outfit, or with none at all: 0x75493a, 0x75513b, 0x7552a4, 0x755322, 0x755461,
//    0x755226, 0x75508c, 0x7553bb and 0x755828 read the outfit unchecked.
//  - 0x7554a5, 0x75409c, 0x7554d7, 0x7540b2, 0x7540c8, 0x753e38, 0x754813, 0x753d9f and 0x7547fe (hair, overlays, category) run
//    with a Sim: 0x7554bc, 0x7540aa, 0x7554fb, 0x7540c0, 0x7540d9, 0x753e43, 0x75481f, 0x753da7 and 0x75480a use it unchecked.
//    So does 0x754e3d when the outfit has hair (0x754e77).
//  - 0x754f26 makes and drops an empty map (0x754f5d) and 0x7550e1 a text (0x755133) that nothing reads; ours do not. Neither
//    shows but in blocks taken and given back, of which only the difference is compared.

#include "ui_sim_editor_fixture.h"

#include "ui/cTSUISimEditorBase.h"

#include <algorithm>

extern "C" const void *const ts2_cTSUISimEditorBase_vftable;

namespace simedit {
namespace {

using A = cTSUISimEditorBaseAdapters;

const void *BaseVTable() { return &ts2_cTSUISimEditorBase_vftable; }
const vtpair::Entry kVtPairs[] = {{"cTSUISimEditorBase", cTSUISimEditorBase::kOriginalVTable, &BaseVTable}};
REGISTER_VT_PAIRS(kVtPairs);

constexpr unsigned kSlots = 95;

struct BaseScene;
BaseScene *gBase = nullptr;

class TestEditor : public cTSUISimEditorBase {
public:
    using cTSUISimEditorBase::cTSUISimEditorBase;
    bool QueryInterface(uint32_t, void **) override { std::abort(); }
    uint32_t AddRef() override { std::abort(); }
    uint32_t Release() override { std::abort(); }
    void DressModel() override { Log("editor.DressModel()"); }
    void MergeOutfit(Outfit *) override { std::abort(); }
    void SetValidParts(uint32_t) override { std::abort(); }
    bool WearsPart(const Key &, uint32_t, uint32_t) override { std::abort(); }
    void NotifyComponentChange(uint32_t) override { std::abort(); }
    void SetOutfit(Outfit *) override { std::abort(); }
    void HoldOutfit(Outfit *) override { std::abort(); }
    void SetHairTone(const Key *tone) override { Log("editor.SetHairTone(" + KeyText(tone) + ")"); }
    const Key *GetHairTone() override;
    const Key *GetShownHairTone() override;
    void WearPart(const Key &, uint32_t, uint32_t) override { std::abort(); }
    void SetActiveCategory(uint32_t) override { std::abort(); }
    void SetWindow(ifaces::cIGZWin *) override { std::abort(); }
    ifaces::cIGZWin *GetWindow() override { std::abort(); }
    SimEditorData *GetShownSim() override;
    SimEditorData *GetEditedSim() override;
    void ApplyHair(const Key *key, uint32_t category) override
    {
        Log("editor.ApplyHair(" + KeyText(key) + "," + Hex(category) + ")");
    }
    void ApplyOverlay(Key key, uint32_t category, uint32_t layer) override
    {
        Log("editor.ApplyOverlay(" + KeyText(&key) + "," + Hex(category) + "," + Hex(layer) + ")");
    }
    void RemoveSim(int32_t) override { std::abort(); }
    void RemoveEditedSim() override { std::abort(); }
};

void **TestVTable()
{
    static TestEditor editor(0);
    return shape::VTableAt(&editor, 0);
}

// A virtual function of the class: its RVA, its slot and our hook's adapter.
struct Entry {
    uint32_t rva;
    unsigned slot;
    const void *ours;
};
#define EDITOR_ENTRY(name, rva, slot) const Entry k##name{rva, slot, Code(&A::name)}
EDITOR_ENTRY(Refresh, 0x755627, 3);
EDITOR_ENTRY(MarkChanged, 0x754187, 10);
EDITOR_ENTRY(ClearChanged, 0x754191, 11);
EDITOR_ENTRY(ApplyBodyToModel, 0x7558bd, 19);
EDITOR_ENTRY(CopyLookFrom, 0x753acd, 22);
EDITOR_ENTRY(SetAgeCode, 0x7545f7, 23);
EDITOR_ENTRY(GetAgeCode, 0x753cb8, 24);
EDITOR_ENTRY(SetGenderCode, 0x754d8e, 25);
EDITOR_ENTRY(GetGenderCode, 0x753e6e, 26);
EDITOR_ENTRY(SetSpecies, 0x7555a6, 27);
EDITOR_ENTRY(GetAllowedParts, 0x753ccf, 29);
EDITOR_ENTRY(GetOutfit, 0x753dae, 31);
EDITOR_ENTRY(SetSkinTone, 0x755523, 35);
EDITOR_ENTRY(GetSkinTone, 0x7540f2, 36);
EDITOR_ENTRY(SetEyeColor, 0x754836, 37);
EDITOR_ENTRY(GetEyeColor, 0x753e62, 38);
EDITOR_ENTRY(SetAltEyeColor, 0x7550e1, 39);
EDITOR_ENTRY(GetAltEyeColor, 0x75403d, 40);
EDITOR_ENTRY(SetCoatFlags, 0x75528f, 41);
EDITOR_ENTRY(GetCoatFlags, 0x754058, 42);
EDITOR_ENTRY(SetCoatLayers, 0x755301, 43);
EDITOR_ENTRY(GetCoatLayers, 0x754067, 44);
EDITOR_ENTRY(SetPsdNames, 0x755448, 45);
EDITOR_ENTRY(GetPsdNames, 0x754085, 46);
EDITOR_ENTRY(SetPbdNames, 0x755211, 47);
EDITOR_ENTRY(GetPbdNames, 0x754049, 48);
EDITOR_ENTRY(SetPaccNames, 0x755077, 49);
EDITOR_ENTRY(GetPaccNames, 0x75402e, 50);
EDITOR_ENTRY(SetPetBodyOption, 0x754633, 51);
EDITOR_ENTRY(GetPetBodyOption, 0x753d7c, 52);
EDITOR_ENTRY(SetCoatShapeMod, 0x755386, 53);
EDITOR_ENTRY(GetCoatShapeMod, 0x754076, 54);
EDITOR_ENTRY(SetHairKey, 0x7554a5, 55);
EDITOR_ENTRY(GetHairKey, 0x75409c, 56);
EDITOR_ENTRY(LoadHairKeys, 0x754e3d, 57);
EDITOR_ENTRY(SetOverlayKey, 0x7554d7, 58);
EDITOR_ENTRY(GetOverlayKeys, 0x7540b2, 59);
EDITOR_ENTRY(CopyOverlayKeys, 0x7540c8, 60);
EDITOR_ENTRY(LoadOverlayKeys, 0x754f26, 61);
EDITOR_ENTRY(GetCategory, 0x753e38, 62);
EDITOR_ENTRY(SetCategory, 0x754813, 63);
EDITOR_ENTRY(GetAllCategories, 0x753d9f, 64);
EDITOR_ENTRY(SetAllCategories, 0x7547fe, 65);
EDITOR_ENTRY(SetPersonality, 0x755053, 68);
EDITOR_ENTRY(GetPersonality, 0x754009, 69);
EDITOR_ENTRY(SetPersonData, 0x754f9a, 70);
EDITOR_ENTRY(GetPersonData, 0x753fde, 71);
EDITOR_ENTRY(SetAspiration, 0x754622, 72);
EDITOR_ENTRY(GetAspiration, 0x753cf3, 73);
EDITOR_ENTRY(SetStarSign, 0x7555df, 74);
EDITOR_ENTRY(GetStarSign, 0x754120, 75);
EDITOR_ENTRY(ShowsHiddenContent, 0x753edd, 76);
EDITOR_ENTRY(Init, 0x75412b, 83);
EDITOR_ENTRY(Shutdown, 0x755601, 84);
EDITOR_ENTRY(CreateSim, 0x753be3, 85);
EDITOR_ENTRY(CopySim, 0x753363, 86);
EDITOR_ENTRY(GetAgeCount, 0x753d40, 89);
EDITOR_ENTRY(GetAgeAt, 0x753cfe, 90);
EDITOR_ENTRY(GetGenderCount, 0x753d6f, 91);
EDITOR_ENTRY(GetGenderAt, 0x753d50, 92);
EDITOR_ENTRY(SaveEditedSim, 0x7542b4, 93);
EDITOR_ENTRY(SaveSim, 0x7542ce, 94);
#undef EDITOR_ENTRY

// What the case starts from.
struct Start {
    uint32_t features = kFeatureBodyParts;
    uint32_t species = kEditorHuman;
    bool sim = true, dna = true, body = true;
    std::string Text() const
    {
        return " species " + N(int32_t(species)) + " sim " + N(sim) + " dna " + N(dna) + " body " + N(body);
    }
};

struct BaseScene : Scene {
    void *object;
    SimEditorData *sim;                // the Sim's data, made by the side's constructor
    SimEditorData *shown, *edited;     // what the editor has: `sim` or null
    void *vtable[kSlots];
    const Key hairTone = K(0x2, 0x21, 0x22, 0x23), shownHairTone = K(0x3, 0x31, 0x32, 0x33);

    BaseScene(difftest::Context &context, int whichSide, bool directRoute) : Scene(context, whichSide, directRoute)
    {
        gBase = this;
        void *const memory = ::operator new(sizeof(SimEditorData));
        std::memset(memory, 0xa7, sizeof(SimEditorData));
        sim = Call<SimEditorData *>(0x752e8a, Code(&SimEditorDataAdapters::Construct), memory);
        sim->mAllCategories = false;
        shown = edited = sim;
        object = ::operator new(sizeof(TestEditor));
        for (OutfitThing *each : {&outfit, &stored}) {
            each->psdNames = Names{Named("psd1"), Named("a psd longer than sixteen")};
            each->pbdNames = Names{Named("pbd1")};
            each->coatLayers.resize(1);
            each->coatLayers[0].mTexture.FromChar("texture");
            each->coatLayers[0].mMask.FromChar("mask");
            each->coatShape.mName.FromChar("shape");
        }
    }
    void Make(uint32_t features)
    {
        std::memset(object, 0xa7, sizeof(TestEditor));
        void *const made = Call<void *>(0x752fdb, &cTSUISimEditorBase_Constructor, object, features);
        Log(made == object ? "constructed" : "the constructor answers something else");
        Log("table " + N(vtpair::IsTableOf(vtpair::WordAt(object, 0), side == 0 ? vtpair::Side::Original : vtpair::Side::Ours,
                                           cTSUISimEditorBase::kOriginalVTable)));
        std::copy_n(side == 0 ? shape::GameVTable(cTSUISimEditorBase::kOriginalVTable) : TestVTable(), kSlots, vtable);
        void *const pure = shape::GameVTable(cTSUISimEditorBase::kOriginalVTable)[5];
        std::replace_if(vtable, vtable + kSlots, [pure](void *slot) { return slot == pure; }, nullptr);
        for (unsigned slot = 0; slot < kSlots; ++slot)
            if (vtable[slot] == nullptr) vtable[slot] = TestVTable()[slot];
        vtable[4] = TestVTable()[4]; // the base's own does nothing, so its call would not show
        shape::VTableAt(object, 0) = vtable;
    }
    void Begin(const Start &start)
    {
        Make(start.body ? start.features : start.features & ~kFeatureBodyParts);
        sim->mNeighbor = neighbor.As<cITSNeighbor>();
        sim->mOutfit = outfit.As<Outfit>();
        if (start.dna) sim->mDNA = dna.As<nTSGenetics::cITSSimDNA>();
        if (start.species != kEditorHuman) Do<void>(kSetSpecies, start.species);
        Do<bool>(kInit);
        if (!start.sim) shown = edited = nullptr;
        Do<void>(kClearChanged);
        Log("begins");
    }
    // The object's words, then the Sim.
    void Dump(const char *when)
    {
        Log(std::string(when) + ": cas=" + Tag(reinterpret_cast<void *>(shape::Word(object, 4))) +
            " body=" + Tag(reinterpret_cast<void *>(shape::Word(object, 8))) + " species=" + Hex(shape::Word(object, 0xc)) +
            " changes=" + Hex(shape::Word(object, 0x10)) + " features=" + Hex(shape::Word(object, 0x14)) +
            " random=" + Hex(shape::Word(object, 0x18)) + "," + Hex(shape::Word(object, 0x1c)) + "," +
            Hex(shape::Word(object, 0x20)) + " unset=" + Hex(shape::Word(object, 0x24)) + "," + Hex(shape::Word(object, 0x28)) +
            "," + Hex(shape::Word(object, 0x2c)));
        DumpSim(*sim, when);
    }
    void Finish()
    {
        Dump("end");
        Call<void>(0x753054, Code(&A::Destroy), object);
        Call<void>(0x5de0f1, Code(&SimEditorDataAdapters::Destroy), sim);
        ::operator delete(object);
        ::operator delete(sim);
        gBase = nullptr;
    }

    template <class R, class... Args> R Do(const Entry &entry, Args... args)
    {
        if (direct) return Call<R>(entry.rva, entry.ours, object, args...);
        const auto fn = reinterpret_cast<R(__thiscall *)(void *, Args...)>(vtable[entry.slot]);
        return Counted([&] { return fn(object, args...); });
    }
    static cRZString Named(const char *text)
    {
        cRZString name;
        name.FromChar(text);
        return name;
    }
};

const cITSUISimEditor::Key *TestEditor::GetHairTone() { return &gBase->hairTone; }
const cITSUISimEditor::Key *TestEditor::GetShownHairTone() { return &gBase->shownHairTone; }
SimEditorData *TestEditor::GetShownSim() { return gBase->shown; }
SimEditorData *TestEditor::GetEditedSim() { return gBase->edited; }

void EachSide(difftest::Context &ctx, const std::string &what, const std::function<void(BaseScene &)> &body)
{
    Both<BaseScene>(ctx, what, body);
}
// `body` for each species, with and without genes and a body part system, and without a Sim.
void EachStart(difftest::Context &ctx, const std::string &what, const std::function<void(BaseScene &)> &body)
{
    for (const uint32_t species : {0u, 1u, 2u, 3u}) {
        for (const int lacks : {0, 1, 2, 3}) {
            const Start start{kFeatureBodyParts, species, lacks != 1, lacks != 2, lacks != 3};
            EachSide(ctx, what + start.Text(), [&](BaseScene &s) {
                s.Begin(start);
                body(s);
            });
        }
    }
}
Start With(uint32_t species) { return {kFeatureBodyParts, species, true, true, true}; }

} // namespace

// ---- life ----

DIFF_TEST(SimEditorBase_Life, 0x752fdb) // with 0x753054, 0x753123, 0x753edd, 0x75412b and 0x755601
{
    Stands stands;
    for (const bool timer : {true, false}) {
        for (const uint32_t features : {0u, 1u, 2u, 3u, 0x80000001u}) {
            EachSide(ctx, "features " + Hex(features) + " timer " + N(timer), [&](BaseScene &s) {
                s.hasTimer = timer;
                s.Make(features);
                s.Dump("new");
                for (const uint32_t asked : {0u, 1u, 2u, 3u, 0x80000000u, 0x80000001u}) {
                    for (const uint32_t all : {0u, 1u, 0x100u, 0x80u})
                        Log("has " + Hex(asked) + "/" + Hex(all) + " " +
                            N(s.Call<bool>(0x753123, Code(&A::HasFeature), s.object, asked, all)));
                }
                Log("hidden content " + N(s.Do<bool>(kShowsHiddenContent)));
                Log("init " + N(s.Do<bool>(kInit)));
                s.Dump("started");
                Log("again " + N(s.Do<bool>(kInit)) + " " + s.Counts());
                Log("shut down " + N(s.Do<bool>(kShutdown)) + " " + s.Counts());
                s.Dump("ended");
                Log("again " + N(s.Do<bool>(kShutdown)));
                s.Do<bool>(kInit); // what the destructor gives back
            });
        }
    }
    EachSide(ctx, "services gone", [](BaseScene &s) {
        s.Make(1);
        s.Do<void>(kSetSpecies, 3u);
        s.Do<bool>(kInit); // a cat's
    });
}

DIFF_TEST(SimEditorBase_ChangesAndRandom, 0x754187) // with 0x754191 and 0x754094
{
    Stands stands;
    EachSide(ctx, "changes", [](BaseScene &s) {
        s.Make(0);
        for (const int32_t change : {1, 0x200}) s.Do<void>(kMarkChanged, change);
        s.Dump("all");
        s.Do<void>(kClearChanged);
        for (const int32_t change : {1, 0x200, 0, 0x201}) s.Do<void>(kMarkChanged, change);
        s.Dump("some");
        for (const uint32_t count : {12u, 1u, 0x7fffffffu, 100u, 0u})
            Log("random " + Hex(s.Call<uint32_t>(0x754094, Code(&A::Random), s.object, count)));
    });
    // The slots whose bodies are other classes' as well do nothing or answer one number.
    EachSide(ctx, "the shared slots", [](BaseScene &s) {
        s.Make(0);
        const auto slot = [&](unsigned at) { return s.vtable[at]; };
        reinterpret_cast<void(__thiscall *)(void *, uint32_t)>(slot(7))(s.object, 5);
        reinterpret_cast<void(__thiscall *)(void *, uint32_t, uint32_t)>(slot(8))(s.object, 5, 6);
        reinterpret_cast<void(__thiscall *)(void *, uint32_t)>(slot(13))(s.object, 5);
        Log("slot 14 " + N(reinterpret_cast<bool(__thiscall *)(void *, uint32_t, uint32_t)>(slot(14))(s.object, 0, 0)));
        Log("slot 15 " + N(reinterpret_cast<bool(__thiscall *)(void *, uint32_t)>(slot(15))(s.object, 0)));
        const auto slot16 = reinterpret_cast<bool(__thiscall *)(void *, uint32_t, uint32_t, uint32_t)>(slot(16));
        Log("slot 16 " + N(slot16(s.object, 1, 1, 1)));
        Log("slot 17 " + N(reinterpret_cast<bool(__thiscall *)(void *)>(slot(17))(s.object)));
        reinterpret_cast<void(__thiscall *)(void *)>(slot(30))(s.object);
        s.Do<void>(kSetSpecies, 2u);
        s.Do<void>(kClearChanged);
        s.Do<void>(kMarkChanged, 0x40);
        Log("changes " + Hex(reinterpret_cast<uint32_t(__thiscall *)(void *)>(slot(9))(s.object)) + " species " +
            Hex(reinterpret_cast<uint32_t(__thiscall *)(void *)>(slot(28))(s.object)));
    });
}

// ---- who the Sim is ----

DIFF_TEST(SimEditorBase_Codes, 0x7545f7) // with 0x753cb8, 0x754d8e, 0x753e6e, 0x7555a6, 0x753d40, 0x753cfe, 0x753d6f, 0x753d50
{
    Stands stands;
    for (const uint32_t code : {0u, 1u, 2u, 3u, 4u, 5u, 7u}) {
        EachStart(ctx, "code " + Hex(code), [code](BaseScene &s) {
            const auto show = [&s](const char *what) {
                Log(std::string(what) + ": age " + Hex(s.Do<uint32_t>(kGetAgeCode)) + " gender " +
                    Hex(s.Do<uint32_t>(kGetGenderCode)) + " changes " + Hex(shape::Word(s.object, 0x10)));
                s.Do<void>(kClearChanged);
            };
            show("start");
            for (int i = 0; i < 2; ++i) {
                s.Do<void>(kSetAgeCode, code);
                show("age set");
                s.Do<void>(kSetGenderCode, code & 1);
                show("gender set");
                s.Do<void>(kSetSpecies, code & 3);
                show("species set");
            }
            std::string line = "ages " + N(int32_t(s.Do<uint32_t>(kGetAgeCount))) + ":";
            for (const uint32_t index : {0u, 1u, 2u, 3u, 4u, 5u, 6u, ~0u}) line += Hex(s.Do<uint32_t>(kGetAgeAt, index)) + " ";
            line += " genders " + N(int32_t(s.Do<uint32_t>(kGetGenderCount))) + ":";
            for (const uint32_t index : {0u, 1u, 2u, ~0u}) line += Hex(s.Do<uint32_t>(kGetGenderAt, index)) + " ";
            Log(line);
        });
    }
}

DIFF_TEST(SimEditorBase_PersonData, 0x754f9a) // with 0x753fde, 0x755053, 0x754009, 0x754622, 0x753cf3, 0x7555df and 0x754120
{
    Stands stands;
    const auto field = [](int32_t value) { return 0x51d50000u | (uint32_t(value) & 0xffff); }; // the upper half is anything
    for (const bool sim : {true, false}) {
        for (const bool neighbor : {true, false}) {
            EachSide(ctx, "person data, sim " + N(sim) + " neighbour " + N(neighbor), [&](BaseScene &s) {
                Start start = With(kEditorCat);
                start.sim = sim;
                s.Begin(start);
                if (!neighbor) s.sim->mNeighbor = nullptr;
                const auto changes = [&s] {
                    Log("changes " + Hex(shape::Word(s.object, 0x10)));
                    s.Do<void>(kClearChanged);
                };
                for (int32_t at = -1; at <= 0xe8; ++at) {
                    for (const int32_t value : {3, 3, -2}) s.Do<void>(kSetPersonData, field(at), field(value));
                    changes();
                    Log("field " + Hex(uint32_t(at)) + " " + N(s.Do<int16_t>(kGetPersonData, field(at))));
                }
                for (const int32_t trait : {0, 1, 2, 3, 4, 5, 6, 0xffff}) {
                    s.Do<void>(kSetPersonality, field(trait), field(trait * 10 + 7));
                    changes();
                    Log("trait " + N(trait) + " " + N(s.Do<int16_t>(kGetPersonality, field(trait))));
                }
                s.Do<void>(kSetAspiration, field(0x40));
                Log("aspiration " + N(s.Do<int16_t>(kGetAspiration)));
                for (const int32_t sign : {-1, 0, 1, 2, 7, 12, 13}) {
                    s.Do<void>(kSetStarSign, field(sign));
                    changes();
                    Log("sign " + N(sign) + " " + N(s.Do<int16_t>(kGetStarSign)));
                }
                for (const int32_t traits : {0x0f, 0x3f0, 0x155, 0x2aa, -1, 0}) {
                    s.Do<void>(kSetPersonData, field(0xc7), field(traits));
                    Log("traits " + Hex(uint32_t(traits)) + " " + N(s.Do<int16_t>(kGetStarSign)));
                }
            });
        }
    }
}

DIFF_TEST(SimEditorBase_ShownAndEdited, 0x753cb8) // what asks for the Sim shown and what for the Sim edited
{
    Stands stands;
    for (const uint32_t species : {0u, 1u}) {
        EachSide(ctx, "species " + N(int32_t(species)), [&](BaseScene &s) {
            s.Begin(With(species));
            void *const memory = ::operator new(sizeof(SimEditorData));
            std::memset(memory, 0xa7, sizeof(SimEditorData));
            auto *const other = s.Call<SimEditorData *>(0x752e8a, Code(&SimEditorDataAdapters::Construct), memory);
            other->mAllCategories = true;
            other->mCategory = 5;
            other->mAge = 2;
            other->mGender = 1;
            other->mSimId = 0x6161;
            other->mNeighbor = s.created.As<cITSNeighbor>();
            other->mOutfit = s.stored.As<Outfit>();
            s.created.attributes[0x2e] = 0x44;
            s.stored.skinTone = K(0x59, 1, 2, 3);
            s.stored.allowedParts = 0x456;
            s.stored.petOptions[1] = K(0x9a, 1, 2, 3);
            const Key hair = K(0x61, 1, 2, 3), tone = K(0x62, 1, 2, 3);
            for (SimEditorData *const each : {s.sim, other}) {
                s.shown = each;
                s.edited = each == other ? s.sim : other;
                const char *const when = each == other ? "the other is shown" : "the other is edited";
                s.Do<void>(kSetHairKey, &hair, 5u);
                s.Do<void>(kSetOverlayKey, tone, 7u, 5u);
                Log(std::string(when) + ": age " + Hex(s.Do<uint32_t>(kGetAgeCode)) + " gender " +
                    Hex(s.Do<uint32_t>(kGetGenderCode)) + " parts " + Hex(s.Do<uint32_t>(kGetAllowedParts)) + " outfit " +
                    Tag(s.Do<void *>(kGetOutfit)) + " skin " + KeyText(s.Do<const Key *>(kGetSkinTone)) + " hair " +
                    KeyText(s.Do<const Key *>(kGetHairKey, 5u)) + " overlays " +
                    KeysText(*s.Do<const SimOverlayKeys *>(kGetOverlayKeys, 5u)) + " category " +
                    Hex(s.Do<uint32_t>(kGetCategory)) + N(s.Do<bool>(kGetAllCategories)) + " aspiration " +
                    N(s.Do<int16_t>(kGetAspiration)) + " option " + KeyText(s.Do<const Key *>(kGetPetBodyOption, 1u)));
                s.Do<void>(kSetCategory, 3u);
                s.Do<void>(kSetAllCategories, 0u);
                s.Do<void>(kSetAgeCode, 1u);
                s.Do<void>(kSetGenderCode, 0u);
                s.Do<void>(kSetSkinTone, &tone);
                s.Do<void>(kSetEyeColor, &tone);
                s.Do<void>(kSetAltEyeColor, &tone);
                s.Do<void>(kSetCoatFlags, 0x51u, 1u);
                s.Do<void>(kSetPetBodyOption, 1u, &tone, 1u);
                s.Do<void>(kSetPersonData, 3, 9);
                s.Do<void>(kRefresh, 1u, 1u);
                s.Do<void>(kApplyBodyToModel);
                s.Do<void>(kSaveEditedSim);
                s.Dump(when);
            }
            DumpSim(*other, "the other at the end");
            s.shown = s.edited = s.sim;
            s.Call<void>(0x5de0f1, Code(&SimEditorDataAdapters::Destroy), other);
            ::operator delete(other);
        });
    }
}

// ---- the look ----

DIFF_TEST(SimEditorBase_Colors, 0x754836) // with 0x755523, 0x7540f2, 0x753e62, 0x7550e1, 0x75403d
{
    Stands stands;
    const Key zero = K(0);
    // The colour set, the one worn and the pet's other eye.
    struct Colors {
        Key set, worn, other;
    };
    const Key red = K(0x100, 1, 2, 3), blue = K(0x200, 1, 2, 3), green = K(0x200, 1, 2, 4);
    const Colors kColors[] = {{red, blue, green}, {red, red, green}, {red, zero, green}, {zero, red, green}, {red, blue, red},
                              {red, blue, zero},  {blue, green, red}, {blue, red, blue}, {zero, zero, zero}};
    int at = 0;
    for (const Colors &colors : kColors) {
        EachStart(ctx, "colours " + N(at++), [&](BaseScene &s) {
            s.outfit.eyeColor = s.outfit.skinTone = colors.worn;
            s.outfit.altEyeColor = colors.other;
            const Key set = colors.set;
            s.Do<void>(kSetSkinTone, &set);
            s.Dump("skin");
            s.Do<void>(kClearChanged);
            s.Do<void>(kSetEyeColor, &set);
            s.Dump("eyes");
            s.Do<void>(kClearChanged);
            s.Do<void>(kSetAltEyeColor, &set);
            s.Dump("other eye");
            if (s.shown == nullptr) return;
            Log("tones " + KeyText(s.Do<const Key *>(kGetSkinTone)) + " " + KeyText(s.Do<const Key *>(kGetEyeColor)) + " " +
                KeyText(s.Do<const Key *>(kGetAltEyeColor)));
        });
    }
    // Without an outfit a skin tone is not set; the edited Sim is asked, not the shown one.
    EachSide(ctx, "no outfit", [&](BaseScene &s) {
        s.Begin(With(kEditorHuman));
        s.sim->mOutfit = nullptr;
        s.Do<void>(kSetSkinTone, &red);
        Log("outfit " + Tag(s.Do<Outfit *>(kGetOutfit)) + " parts " + Hex(s.Do<uint32_t>(kGetAllowedParts)));
    });
}

DIFF_TEST(SimEditorBase_OutfitAndParts, 0x753dae) // with 0x753ccf
{
    Stands stands;
    EachStart(ctx, "outfit", [](BaseScene &s) {
        Log("outfit " + Tag(s.Do<Outfit *>(kGetOutfit)) + " parts " + Hex(s.Do<uint32_t>(kGetAllowedParts)));
    });
    EachSide(ctx, "shown and edited differ", [](BaseScene &s) {
        s.Begin(With(kEditorHuman));
        s.edited = nullptr;
        Log("outfit " + Tag(s.Do<Outfit *>(kGetOutfit)) + " age " + Hex(s.Do<uint32_t>(kGetAgeCode)));
        const Key tone = K(1, 2, 3, 4);
        s.Do<void>(kSetSkinTone, &tone);
        s.shown = nullptr;
        s.edited = s.sim;
        s.Do<void>(kSetSkinTone, &tone);
        Log("outfit " + Tag(s.Do<Outfit *>(kGetOutfit)) + " age " + Hex(s.Do<uint32_t>(kGetAgeCode)));
    });
}

DIFF_TEST(SimEditorBase_Coat, 0x755301) // with 0x75528f, 0x754058, 0x754067, 0x755386, 0x754076
{
    Stands stands;
    for (const bool same : {false, true}) {
        for (const uint32_t force : {0u, 1u, 0x100u, 0x80u}) {
            EachStart(ctx, "coat, same " + N(same) + " force " + Hex(force), [&](BaseScene &s) {
                CoatLayers layers = s.outfit.coatLayers;
                nTSCASCore::CoatShapeMod mod;
                mod.mName.FromChar("shape");
                if (!same) {
                    layers.resize(2);
                    mod.mAmount = 0.5f;
                }
                const auto changed = [&s](const char *what) {
                    s.Dump(what);
                    s.Do<void>(kClearChanged);
                };
                s.Do<void>(kSetCoatFlags, same ? 0x33u : 0x44u, force);
                changed("flags");
                Log("layers " + N(s.Do<bool>(kSetCoatLayers, &layers, force)));
                changed("layers");
                const CoatLayers none;
                Log("no layers " + N(s.Do<bool>(kSetCoatLayers, &none, force)));
                changed("no layers");
                s.Do<void>(kSetCoatShapeMod, &mod, force);
                changed("shape");
                if (s.shown == nullptr) return;
                const auto *const shape = s.Do<const nTSCASCore::CoatShapeMod *>(kGetCoatShapeMod);
                Log("coat " + Hex(s.Do<uint32_t>(kGetCoatFlags)) + LayersText(*s.Do<const CoatLayers *>(kGetCoatLayers)) +
                    ShapeText(shape->mName, shape->mAmount));
            });
        }
    }
    // One layer against one that differs in a field.
    for (const int field : {0, 1, 2}) {
        EachSide(ctx, "layer field " + N(field), [field](BaseScene &s) {
            s.Begin(With(kEditorLargeDog));
            CoatLayers layers = s.outfit.coatLayers;
            if (field == 0) layers[0].mTexture.FromChar("another");
            if (field == 1) layers[0].mMask.FromChar("another");
            if (field == 2) layers[0].mMaskAmount = 9;
            Log("layers " + N(s.Do<bool>(kSetCoatLayers, &layers, 0u)));
        });
    }
}

DIFF_TEST(SimEditorBase_Names, 0x755211) // with 0x755448, 0x754085, 0x754049, 0x755077 and 0x75402e
{
    Stands stands;
    const char *const kLists[][2] = {
        {"pbd1", nullptr}, {"pbd2", nullptr}, {"pbd1", "a second longer than sixteen"}, {nullptr, nullptr}};
    int at = 0;
    for (const auto &list : kLists) {
        for (const uint32_t force : {0u, 1u, 0x100u, 0x80u}) {
            EachStart(ctx, "names " + N(at) + " force " + Hex(force), [&](BaseScene &s) {
                Names names;
                for (const char *const text : list)
                    if (text) names.push_back(BaseScene::Named(text));
                s.outfit.paccNames = Names(s.outfit.pbdNames);
                const auto changed = [&s](const char *what) {
                    s.Dump(what);
                    s.Do<void>(kClearChanged);
                };
                const auto show = [&s] {
                    if (s.shown == nullptr) return;
                    Log("names " + NamesText(*s.Do<const Names *>(kGetPsdNames)) +
                        NamesText(*s.Do<const Names *>(kGetPbdNames)) + NamesText(*s.Do<const Names *>(kGetPaccNames)));
                };
                show(); // each list its own
                s.Do<void>(kSetPsdNames, &names);
                changed("psd");
                s.Do<void>(kSetPbdNames, &names, force);
                changed("pbd");
                s.Do<void>(kSetPaccNames, &names, force);
                changed("pacc");
                show();
            });
        }
        ++at;
    }
}

DIFF_TEST(SimEditorBase_PetBodyOption, 0x754633) // with 0x753d7c
{
    Stands stands;
    for (const uint32_t index : {0u, 1u, 2u}) { // the ears, the tail; neither
        for (const uint32_t force : {0u, 1u, 0x100u, 0x80u}) {
            for (const int worn : {0, 1, 2}) { // the outfit has another, the same; there is none
                EachStart(ctx, "option " + Hex(index) + " force " + Hex(force) + " worn " + N(worn), [&](BaseScene &s) {
                    const Key option = K(0x35 + 0x10 * index, 6, 7, worn == 1 ? 8 : 9);
                    if (worn == 2) s.sim->mOutfit = nullptr;
                    s.sim->mOutfits[3][0] = s.stored.As<Outfit>(); // the grown pet's own
                    for (int i = 0; i < 2; ++i) s.Do<void>(kSetPetBodyOption, index, &option, force);
                    Log("option " + KeyText(s.Do<const Key *>(kGetPetBodyOption, index)));
                });
            }
        }
    }
}

DIFF_TEST(SimEditorBase_CopyLookFrom, 0x753acd)
{
    Stands stands;
    for (int bit = -1; bit <= 32; ++bit) {
        const uint32_t aspects = bit < 0 ? 0u : bit == 32 ? ~0u : 1u << bit;
        for (const uint32_t species : {0u, 1u}) {
            EachSide(ctx, "aspects " + Hex(aspects) + " species " + N(int32_t(species)), [&](BaseScene &s) {
                s.Begin(With(species));
                s.stored.coatFlags = 0x77;
                s.stored.petOptions[0] = K(0x99, 1, 2, 3);
                s.stored.petOptions[1] = K(0x9a, 1, 2, 3);
                s.stored.paccNames = Names{BaseScene::Named("pacc")};
                s.stored.pbdNames = Names{BaseScene::Named("another pbd")};
                s.stored.eyeColor = K(0x9b, 1, 2, 3);
                s.stored.altEyeColor = K(0x9c, 1, 2, 3);
                s.stored.coatLayers[0].mMaskAmount = 4;
                s.Do<void>(kCopyLookFrom, s.stored.get(), aspects);
                s.Dump("copied");
                s.Do<void>(kClearChanged);
                s.Do<void>(kCopyLookFrom, s.stored.get(), aspects); // over the same look
            });
        }
    }
}

// ---- hair, overlays and categories ----

DIFF_TEST(SimEditorBase_HairAndOverlays, 0x7554a5) // with 0x75409c, 0x754e3d, 0x7554d7, 0x7540b2, 0x7540c8 and 0x754f26
{
    Stands stands;
    for (const uint32_t gender : {0u, 1u}) {
        for (const uint32_t category : {0u, 1u, 12u, 13u}) {
            EachSide(ctx, "category " + Hex(category) + " gender " + Hex(gender), [&](BaseScene &s) {
                s.Begin(With(kEditorHuman));
                s.sim->mGender = gender;
                const Key hair = K(0x66, 1, 2, 3);
                s.Do<void>(kSetHairKey, &hair, category);
                s.Do<void>(kSetOverlayKey, K(0x67, 1, 2, 3), 4u, category);
                s.Do<void>(kSetOverlayKey, K(0x68, 1, 2, 3), 2u, category);
                for (const uint32_t asked : {0u, 1u, 12u, 13u}) {
                    alignas(SimOverlayKeys) uint8_t memory[sizeof(SimOverlayKeys)];
                    auto *const copy = reinterpret_cast<SimOverlayKeys *>(memory);
                    // A returned object: its address comes first.
                    SimOverlayKeys *const made = s.Do<SimOverlayKeys *>(kCopyOverlayKeys, copy, asked);
                    Log("hair " + KeyText(s.Do<const Key *>(kGetHairKey, asked)) + " overlays " +
                        KeysText(*s.Do<const SimOverlayKeys *>(kGetOverlayKeys, asked)) + " copied " + KeysText(*copy) +
                        N(made == copy));
                    s.Counted([copy] { copy->~SimOverlayKeys(); });
                }
            });
        }
    }
    EachSide(ctx, "loaded from an outfit", [](BaseScene &s) {
        s.Begin(With(kEditorHuman));
        for (const uint32_t part : {nTSCASCore::kPartHair, nTSCASCore::kPartAccessory}) {
            s.stored.Wear(part, 1, 2);
            s.stored.Wear(part, 0x10, 0);
            s.stored.Wear(part, 1u << 12, 1);
            s.stored.Wear(part, 1u << 13, 1);
        }
        s.Do<void>(kLoadHairKeys, s.stored.get());
        s.Dump("hair loaded");
        s.stored.logsFinds = true;
        s.Do<void>(kLoadOverlayKeys, s.stored.get());
    });
}

DIFF_TEST(SimEditorBase_Category, 0x754813) // with 0x753e38, 0x753d9f and 0x7547fe
{
    Stands stands;
    EachSide(ctx, "category", [](BaseScene &s) {
        s.Begin(With(kEditorHuman));
        Log("category " + Hex(s.Do<uint32_t>(kGetCategory)));
        s.Do<void>(kSetCategory, 0x12345u);
        Log("category " + Hex(s.Do<uint32_t>(kGetCategory)));
        for (const uint32_t all : {1u, 0u, 0xff01u, 0xff00u}) {
            s.Do<void>(kSetAllCategories, all);
            Log("all " + N(s.Do<bool>(kGetAllCategories)));
        }
    });
}

// ---- showing the changes ----

DIFF_TEST(SimEditorBase_Refresh, 0x755627)
{
    Stands stands;
    const int32_t kChanges[] = {0, 1, 2, 4, 8, 0x10, 0x20, 0x80, 0x200, 0x400, 0x800, 0x7e9, -1};
    for (const int32_t changes : kChanges) {
        for (const uint32_t rebuild : {0u, 1u, 0xff00u}) {
            for (const uint32_t repaint : {0u, 1u, 0xff00u}) {
                EachStart(ctx, "changes " + Hex(uint32_t(changes)) + " " + Hex(rebuild) + "/" + Hex(repaint), [&](BaseScene &s) {
                    s.sim->mAge = 2;
                    s.sim->mGender = 1;
                    s.Counted([&] {
                        for (const uint32_t category : {0u, 2u, 3u, 6u, 12u})
                            s.sim->SetHairKey(category, &s.shownHairTone, SimEditorData::kHairOfOwnGender);
                        for (const uint32_t category : {1u, 5u, 9u}) {
                            s.sim->SetOverlayKey(category, 7, K(category, 1, 1, 1));
                            s.sim->SetOverlayKey(category, 3, K(category, 2, 2, 2));
                        }
                    });
                    s.Do<void>(kMarkChanged, changes);
                    s.Do<void>(kRefresh, rebuild, repaint);
                });
            }
        }
    }
}

DIFF_TEST(SimEditorBase_ApplyBodyToModel, 0x7558bd)
{
    Stands stands;
    for (const bool model : {false, true}) {
        EachStart(ctx, "model " + N(model), [model](BaseScene &s) {
            if (model) HoldModel(*s.sim, s.model);
            s.sim->mAge = 2;
            s.sim->mGender = 1;
            s.Do<void>(kApplyBodyToModel);
        });
    }
}

// ---- making and storing the Sim ----

DIFF_TEST(SimEditorBase_CreateSim, 0x753be3)
{
    Stands stands;
    for (const int32_t id : {0x22, -1}) {
        EachStart(ctx, "made " + N(id), [id](BaseScene &s) {
            s.createdId = id;
            for (const uint32_t age : {0u, 3u, 4u})
                Log("id " + N(s.Do<int32_t>(kCreateSim, age, age & 1)));
        });
    }
}

DIFF_TEST(SimEditorBase_CopySim, 0x753363)
{
    Stands stands;
    for (const int32_t id : {0x11, 0x33}) {
        for (const uint32_t species : {0u, 1u, 2u, 3u, 4u}) {
            for (const bool stored : {true, false}) {
                EachSide(ctx, "copies " + N(id) + " species " + N(int32_t(species)) + " outfit " + N(stored), [&](BaseScene &s) {
                    s.Begin(With(kEditorLargeDog));
                    s.storedLoads = stored;
                    s.neighbor.attributes[cTSNeighbor::kSpeciesAttribute] = species;
                    s.neighbor.ages = 0x10;
                    s.neighbor.genders = 2;
                    Log("id " + N(s.Do<int32_t>(kCopySim, id)));
                });
            }
        }
    }
}

DIFF_TEST(SimEditorBase_SaveSim, 0x7542ce) // with 0x7542b4
{
    Stands stands;
    for (const uint32_t job : {0u, 1u, 0xff00u}) {
        for (const bool outfit : {true, false}) {
            for (const uint32_t species : {0u, 1u, 2u, 3u}) {
                for (const int lacks : {0, 1, 2}) {
                    // A pet's look is in the body part system, which an editor of pets has (see the narrowing).
                    const Start start{kFeatureBodyParts, species, lacks != 1, lacks != 2, true};
                    EachSide(ctx, "saves, job " + Hex(job) + " outfit " + N(outfit) + start.Text(), [&](BaseScene &s) {
                        s.Begin(start);
                        if (!outfit) s.sim->mOutfit = nullptr;
                        s.sim->mSimId = 0x5151;
                        s.collected[0] = Names{BaseScene::Named("psd"), BaseScene::Named("a second psd, a long one")};
                        s.collected[1] = Names{BaseScene::Named("pbd, a long one of them")};
                        s.collected[2] = Names{BaseScene::Named("pacc")};
                        s.Do<void>(kSaveSim, s.edited, job);
                        s.Do<void>(kSaveEditedSim);
                    });
                }
            }
        }
    }
    EachSide(ctx, "without a body part system", [](BaseScene &s) {
        s.Begin({0, kEditorHuman, true, true, true});
        s.Do<void>(kSaveSim, s.edited, 1u);
    });
}

} // namespace simedit
