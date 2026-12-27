// Differential tests of nTSSG::cApplyUserLightState (lane 261124l, scenegraph SG-LIGHT; src/sg/cApplyUserLightState.h),
// in the world of tests/sg_shader_attr_fx.h, which this file extends:
//   - the original's parts are the image's: the image's operator new 0x824632 and the constructor 0x3a4060 (the only
//     producer, nTSSG::cUserLightCommand's slot 4 0x3a5460, does the same); ours are `new`;
//   - the item's +0x3c is a table of 32 holders, each a word holding a light's cILight face (the light block + 0x2c,
//     as nTSSG's cLightT<cILight> lights are laid out); the item's +0x30/+0x34 key words are drawn (any nibbles: the
//     index stays under 16, so the table is never overrun);
//   - each light block is filled for the part's kind, as the game's light classes hold their fields: a user light's
//     flag (+0x50) and render state command (+0x54, a header and drawn words); a shade light's four floats (+0x4c);
//     a projective texture light's texture handle (+0x4c), two drawn matrices (+0x50, +0x90) and its flag (+0xd0);
//     a terrain shade light's lighting manager (+0x4c), a fake whose slot 33 (AmbientImageAt 0x2df290: the position,
//     the colour out; a bool) notes the position and fills the colour or not;
//   - the item's +0x2c is a holder whose word is a node fake: slot 54 (cICompositionTreeNode::GetWorldTransform, a
//     cRigidTransform by hidden pointer) notes its call and gives seven drawn floats;
//   - the texture manager (planted in GetCachedQueriedObject's cache 0x10f8f94, as cTextureManager is) notes slots 17
//     (FindOrLoad, its name), 18, 19 and 23; its textures (cITexture) note slots 3 (Restore) and 8 (GetDeviceTexture);
//     the device state's slot 13 (SetTexture) notes the stage and the texture.
#include "sg_shader_attr_fx.h"

#include "sg/cApplyUserLightState.h"

#include <string>

namespace {

using nTSSG::cApplyUserLightState;

struct Fake {
    void **vt;
};
void __fastcall FakeTrap(Fake *, void *) { Note({0xdeab}); }

void NoteText(uint32_t tag, const char *text)
{
    const std::string s(text);
    gLog.push_back(tag);
    gLog.push_back(static_cast<uint32_t>(s.size()));
    for (size_t i = 0; i < s.size(); i += 4) {
        uint32_t w = 0;
        std::memcpy(&w, s.data() + i, s.size() - i < 4 ? s.size() - i : 4);
        gLog.push_back(w);
    }
    gLog.push_back(0xeeeeeeee);
}

// ---- the textures and the manager ----
constexpr uint32_t kTextures = 4;
void *gTextureVTable[16];
struct FakeTexture {
    void **vt;
    uint32_t id;
    uint32_t device; // what GetDeviceTexture gives (its address)
};
FakeTexture gTextures[kTextures];
uint32_t TextureId(const void *p)
{
    for (uint32_t i = 0; i < kTextures; ++i)
        if (p == &gTextures[i].device) return 0x200 + i;
    return p ? 0xbad2bad2 : 0;
}
void __fastcall TextureRestore(FakeTexture *self, void *) { Note({0x83, self->id}); }
void *__fastcall TextureGetDevice(FakeTexture *self, void *, uint32_t face)
{
    Note({0x88, self->id, face});
    return &self->device;
}

void *gManagerVTable2[32];
Fake gTextureManager{gManagerVTable2};
uint32_t gFoundId;
uint32_t __fastcall ManagerFind(Fake *, void *, const char *name)
{
    NoteText(0x91, name);
    return gFoundId;
}
void __fastcall ManagerAddRef(Fake *, void *, uint32_t id) { Note({0x92, id}); }
void __fastcall ManagerRelease(Fake *, void *, uint32_t id) { Note({0x93, id}); }
void *__fastcall ManagerGet(Fake *, void *, uint32_t id)
{
    Note({0x97, id});
    return &gTextures[id % kTextures];
}

void __fastcall StateSetTexture(State *, void *, uint32_t stage, void *texture) { Note({13, stage, TextureId(texture)}); }

// ---- the node ----
void *gNodeVTable[60];
Fake gNode{gNodeVTable};
Fake *gNodeHolder = &gNode;
uint32_t gWorld[7];
uint32_t *__fastcall NodeWorld(Fake *, void *, uint32_t *out)
{
    Note({54});
    std::memcpy(out, gWorld, sizeof gWorld);
    return out;
}

// ---- the lighting manager (a terrain shade light's) ----
void *gLightingVTable[40];
Fake gLighting{gLightingVTable};
bool gAmbientFound;
uint32_t gAmbient[3];
bool __fastcall LightingAmbient(Fake *, void *, const uint32_t *position, uint32_t *out)
{
    Note({33, position[0], position[1], position[2], position == gWorld ? 1u : 0u, out[0], out[1], out[2]});
    if (gAmbientFound) std::memcpy(out, gAmbient, sizeof gAmbient);
    return gAmbientFound;
}

// ---- the lights ----
constexpr uint32_t kLights = 32;
alignas(16) uint8_t gLightBlocks[kLights][0xe4];
uint32_t gHolders[kLights];  // each the light's cILight face (block + 0x2c)
uint32_t *gTable[kLights];   // the item's +0x3c: the holders

uint32_t PickWord(std::mt19937 &rng)
{
    if (rng() % 12 == 0) return 0x7fc00000u | (rng() & 0x3fffff) | (rng() % 2 ? 0x80000000u : 0); // a NaN of its own
    return Bits(PickFloat(rng));
}
void Put(uint8_t *block, uint32_t at, uint32_t v) { std::memcpy(block + at, &v, 4); }

// The light blocks for a part of `kind`.
void FillLights(uint32_t kind, std::mt19937 &rng)
{
    for (uint32_t i = 0; i < kLights; ++i) {
        uint8_t *const b = gLightBlocks[i];
        for (uint8_t &c : gLightBlocks[i]) c = static_cast<uint8_t>(rng());
        switch (kind) {
        case cApplyUserLightState::kUserLight:
        case cApplyUserLightState::kUserLight9: {
            b[0x50] = static_cast<uint8_t>(rng() % 3 ? 1 + rng() % 255 : 0);
            static const uint16_t sizes[] = {8, 12, 16, 0x14, 0x20, 0x48};
            Put(b, 0x54, static_cast<uint32_t>(gImageBase) + 0xda0000 + 4 * (rng() % 0x400));
            b[0x58] = static_cast<uint8_t>(rng());
            const uint16_t size = sizes[rng() % 6];
            std::memcpy(b + 0x5a, &size, 2);
            break;
        }
        case cApplyUserLightState::kShadeLight:
            for (uint32_t k = 0; k < 4; ++k) Put(b, 0x4c + 4 * k, rng() % 3 ? Bits(PickFloat(rng) / 1000.0f) : PickWord(rng));
            break;
        case cApplyUserLightState::kProjectiveLight:
            Put(b, 0x4c, rng() % 16);
            for (uint32_t k = 0; k < 32; ++k) Put(b, 0x50 + 4 * k, Bits(PickFloat(rng)));
            b[0xd0] = static_cast<uint8_t>(rng() % 2);
            break;
        case cApplyUserLightState::kTerrainShadeLight: {
            Fake *const m = &gLighting;
            std::memcpy(b + 0x4c, &m, 4);
            break;
        }
        default: break;
        }
        gHolders[i] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(b + 0x2c));
        gTable[i] = &gHolders[i];
    }
    gAmbientFound = rng() % 3 != 0;
    for (uint32_t &w : gAmbient) w = rng() % 3 ? Bits(PickFloat(rng) / 1000.0f) : PickWord(rng);
}

void UserLightWorld(std::mt19937 &rng)
{
    for (void *&v : gTextureVTable) v = reinterpret_cast<void *>(&FakeTrap);
    gTextureVTable[3] = reinterpret_cast<void *>(&TextureRestore);
    gTextureVTable[8] = reinterpret_cast<void *>(&TextureGetDevice);
    for (uint32_t i = 0; i < kTextures; ++i) gTextures[i] = {gTextureVTable, 0x100 + i, 0};
    for (void *&v : gManagerVTable2) v = reinterpret_cast<void *>(&FakeTrap);
    gManagerVTable2[17] = reinterpret_cast<void *>(&ManagerFind);
    gManagerVTable2[18] = reinterpret_cast<void *>(&ManagerAddRef);
    gManagerVTable2[19] = reinterpret_cast<void *>(&ManagerRelease);
    gManagerVTable2[23] = reinterpret_cast<void *>(&ManagerGet);
    // Always found: the game's DefaultWhiteA1Texture is built in (with none, Get gives null and both sides fault).
    gFoundId = rng() % 16;
    gStateVTable[13] = reinterpret_cast<void *>(&StateSetTexture);
    for (void *&v : gNodeVTable) v = reinterpret_cast<void *>(&FakeTrap);
    gNodeVTable[54] = reinterpret_cast<void *>(&NodeWorld);
    for (uint32_t &w : gWorld) w = Bits(PickFloat(rng));
    Fake **const holder = &gNodeHolder;
    std::memcpy(gItem + 0x2c, &holder, 4);
    for (void *&v : gLightingVTable) v = reinterpret_cast<void *>(&FakeTrap);
    gLightingVTable[33] = reinterpret_cast<void *>(&LightingAmbient);
    uint32_t *const *const table = gTable;
    std::memcpy(gItem + 0x3c, &table, 4);
    // The transform: a frame of chosen floats, now and then a raw word (the flags word drawn).
    for (uint32_t &w : gTransforms[0]) w = rng() % 8 ? Bits(PickFloat(rng)) : rng();
    gTransforms[0][12] = rng() % 4;
    const uint32_t *const t = gTransforms[0];
    std::memcpy(gItem + 0x28, &t, 4);
}

// Plants the texture manager fake in the cache 0x10f8f94 for a test's run.
struct World {
    void **cache;
    void *saved;
    explicit World(difftest::Context &ctx) : cache(ctx.image.At<void *>(0x10f8f94)), saved(*cache)
    {
        gImageBase = ctx.image.Base();
        gWorldExtra = &UserLightWorld;
        *cache = &gTextureManager;
    }
    ~World()
    {
        *cache = saved;
        gWorldExtra = nullptr;
    }
};

const Leaf &UserLightLeaf()
{
    static const Leaf leaf = {
        "cApplyUserLightState", 0xdbd61c, 0, 0x3a4060, 0x3a4440, 14,
        {{0, 0x3a5bc0}, {3, 0x140fe0}, {7, 0x3a58e0}, {8, 0x3a5810}, {10, 0x15e510}, {11, 0x3a46f0}, {12, 0x3a4d20}, {14, 0x3a4610}, {15, 0x3a5770},
         {16, 0x3a5930}},
        nullptr, sizeof(cApplyUserLightState), nullptr, 0xffffffffu, nullptr, nullptr};
    return leaf;
}

// A part of the side's: the image's new and constructor, or ours.
void *Make(difftest::Context &ctx, bool original, uint32_t kind, uint32_t index)
{
    if (!original) return new cApplyUserLightState(kind, index);
    using New = void *(__cdecl *)(size_t);
    using Ctor = void *(__thiscall *)(void *, uint32_t, uint32_t);
    void *const p = ctx.Original<New>(0x824632)(0x18);
    return ctx.Original<Ctor>(0x3a4060)(p, kind, index);
}

// A kind: mostly 7..12, now and then one outside (Init refuses those; Apply then does nothing but find the holder).
// Never 0: Apply reads the key word (kind - 1) >> 3 before it looks at the kind, which for 0 is far outside the item
// on both sides (no producer makes one: cUserLightCommand's kinds are light types).
uint32_t PickKind(std::mt19937 &rng)
{
    switch (rng() % 10) {
    case 0: return 1 + rng() % 6;
    case 1: return 13 + rng() % 3;
    default: return 7 + rng() % 6;
    }
}

uint32_t gKey[2];

// Init with drawn key words (kinds 7..12 read nibbles 6..12), a caps word and check and report words.
void NoteInit(void *p, std::mt19937 &rng)
{
    for (uint32_t &w : gKey) w = rng();
    const uint32_t caps = rng(), check = rng(), report = rng();
    const bool r = Slot<bool>(p, 8, reinterpret_cast<void *>(uintptr_t(caps)), static_cast<void *>(gKey),
                              reinterpret_cast<void *>(uintptr_t(check)), reinterpret_cast<void *>(uintptr_t(report)));
    Note({0x66, uint32_t(r), Slot<uint32_t>(p, 6)});
}

void NoteApply(void *p)
{
    Slot<void>(p, 11, static_cast<void *>(gContext), static_cast<void *>(gItem));
    Note({0x61});
}

void NoteSlot12(void *p, std::mt19937 &rng)
{
    for (uint32_t &w : gKey) w = rng();
    Slot<void>(p, 12, static_cast<void *>(&gState), static_cast<const void *>(gKey));
    Note({0x64});
}

void NoteRelease(void *p)
{
    difftest::FreeRecorder freed;
    const uint32_t r = Slot<uint32_t>(p, 2);
    freed.Stop();
    Note({0x43, r, uint32_t(freed.Count()), uint32_t(freed.Freed(p))});
}

bool CheckSlots(difftest::Context &ctx, void *gameObject)
{
    const Leaf &l = UserLightLeaf();
    return CheckVTable(ctx, l, gameObject);
}

} // namespace

// The constructor 0x3a4060 (the templates' 0x3a4040, 0x3a4020) and every slot on two parts: QueryInterface 0x3a5bc0
// (falling through to the component's 0x3a5b90 for the base ids), IsEquivalent 0x3a58e0, AddRef,
// Init 0x3a5810 (the template's hash 0x3a57d0), Slot10 (the shared 0x15e510), Apply 0x3a46f0, Slot12 0x3a4d20, the
// shared defaults, IsEquivalent with HashParams (shared_vf_3a5770) and EqualParams (shared_vf_3a5930), and the last
// Release through the deleting destructor 0x3a4610 (the destructors 0x3a4440, 0x3a4430).
DIFF_TEST(sg_apply_user_light_state, 0x3a4060)
{
    World world(ctx);
    const Leaf &l = UserLightLeaf();
    CheckSides(ctx, l.name, 1500, [&](bool original, std::mt19937 &rng) {
        const uint32_t kind = PickKind(rng);
        const bool same = rng() % 3 == 0;
        const uint32_t kindB = same ? kind : PickKind(rng);
        const uint32_t index = rng() % 16, indexB = same && rng() % 2 ? index : rng() % 16;
        FillLights(kind, rng);
        void *const a = Make(ctx, original, kind, index);
        void *const b = Make(ctx, original, kindB, indexB);
        if (original && !CheckSlots(ctx, a)) return;
        Slot<uint32_t>(a, 1);
        Slot<uint32_t>(b, 1);
        NoteFields(a, l, 0x41);
        NoteFields(b, l, 0x41);
        for (int k = 0; k < 10; ++k) {
            switch (rng() % 8) {
            case 0:
            case 1: NoteInit(a, rng); break;
            case 2:
            case 3: NoteApply(a); break;
            case 4: NoteSlot12(a, rng); break;
            case 5: {
                Note({0x60, Slot<uint32_t>(a, 10)});
                Slot<void>(a, 13, static_cast<void *>(gContext));
                Slot<void>(a, 3);
                Slot<void>(a, 9, static_cast<void *>(&gState), static_cast<void *>(gContext));
                // The controller's iid (0x6d59b79a) hands the part out uncounted (the image's 0x3a5bc0): the count is
                // noted, and a reference given back only when one was taken.
                void *out = nullptr;
                const uint32_t iids[] = {0x2d2df503, 0x6d59b799, 0x6d59b79a, 0x9c544810, 0, rng()};
                const uint32_t before = static_cast<uint32_t *>(a)[1];
                const bool r = Slot<bool>(a, 0, iids[rng() % 6], &out);
                const uint32_t after = static_cast<uint32_t *>(a)[1];
                Note({0x62, uint32_t(r), uint32_t(out == a), uint32_t(out == nullptr), after - before});
                if (out && after != before) Slot<uint32_t>(a, 2);
                break;
            }
            default:
                NoteInit(b, rng);
                Note({0x67, uint32_t(Slot<bool>(a, 7, b)), Slot<uint32_t>(a, 15), uint32_t(Slot<bool>(a, 16, b))});
                break;
            }
        }
        NoteFields(a, l, 0x42);
        NoteFields(b, l, 0x42);
        NoteRelease(a);
        NoteRelease(b);
    });
}

// Apply 0x3a46f0 on fresh parts of each kind: the holder found, the light's commands, texture and matrices.
DIFF_TEST(sg_apply_user_light_state_apply, 0x3a46f0)
{
    World world(ctx);
    CheckSides(ctx, "apply", 4000, [&](bool original, std::mt19937 &rng) {
        const uint32_t kind = rng() % 8 ? 7 + rng() % 6 : PickKind(rng);
        FillLights(kind, rng);
        void *const p = Make(ctx, original, kind, rng() % 16);
        Slot<uint32_t>(p, 1);
        NoteApply(p);
        if (rng() % 2) NoteApply(p);
        Slot<uint32_t>(p, 2);
    });
}

// Init 0x3a5810 on fresh parts: the kind's range and the index against the key's run.
DIFF_TEST(sg_apply_user_light_state_init, 0x3a5810)
{
    World world(ctx);
    const Leaf &l = UserLightLeaf();
    CheckSides(ctx, "init", 3000, [&](bool original, std::mt19937 &rng) {
        const uint32_t kind = PickKind(rng);
        void *const p = Make(ctx, original, kind, rng() % 4 ? rng() % 16 : rng());
        Slot<uint32_t>(p, 1);
        NoteInit(p, rng);
        NoteInit(p, rng);
        NoteFields(p, l, 0x41);
        Slot<uint32_t>(p, 2);
    });
}

// Slot12 0x3a4d20 on fresh parts: a projective light's default texture, projection and matrices (other kinds nothing).
DIFF_TEST(sg_apply_user_light_state_slot12, 0x3a4d20)
{
    World world(ctx);
    CheckSides(ctx, "slot12", 500, [&](bool original, std::mt19937 &rng) {
        const uint32_t kind = rng() % 2 ? uint32_t(cApplyUserLightState::kProjectiveLight) : PickKind(rng);
        void *const p = Make(ctx, original, kind, rng() % 16);
        Slot<uint32_t>(p, 1);
        NoteSlot12(p, rng);
        Slot<uint32_t>(p, 2);
    });
}
