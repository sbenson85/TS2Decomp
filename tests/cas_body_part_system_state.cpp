// Differential tests for nTSCASCore::cTSCASBodyPartSystem's state: the archetypes of the age (slots 6 0xcf6ee0, 7 0xcf3280), the
// snapshots (slots 12 0xcf74c0, 13 0xcf73e0), the age (slot 71 0xcf85e0), the morph-record purge (face-0 slot 13 0xcf6ff0), and
// what it forgets of the parts (0xce9530, 0xcebb70, 0xcf69a0, 0xcf8670). Its resets are in cas_body_part_system_reset.cpp.
// Each runs on a system with containers of its own per side (cas_body_part_system_tables.h), which the functions change for
// real, helpers included; only the other slots they call are recording fakes.
#include "cas_body_part_system_state.h"
#include "cas/cTSSimOutfitData.h"
#include "code_patch.h"

namespace {

using namespace bpt;
using System = nTSCASCore::cTSCASBodyPartSystem;

uint32_t Word(const void *p, int k)
{
    uint32_t w;
    std::memcpy(&w, static_cast<const uint8_t *>(p) + 4 * k, 4);
    return w;
}

void __fastcall F_cf8fd0(void *self, void *) { gEvents.push_back({0xcf8fd0, Rel(self)}); }
void __fastcall F_cf9340(void *self, void *) { gEvents.push_back({0xcf9340, Rel(self)}); }
void __fastcall Slot71(void *self, void *, uint32_t code) { gEvents.push_back({71, Rel(self), code}); }
template <int kSlot> void __fastcall SlotBlock(void *self, void *, const void *p)
{
    const auto records = static_cast<uint32_t>(static_cast<const Iface *>(self)->mStack->size()); // as the call finds the stack
    gEvents.push_back({static_cast<uint32_t>(kSlot), Rel(self), Word(p, 0), Word(p, 1), Word(p, 2), Word(p, 3), records});
}

const auto kRandomName = [](std::mt19937 &rng) { return rng() % 8 == 0 ? "nothing_like_it" : RandomName(rng); };

} // namespace

// ---- The archetypes of the current age (slots 6, 7) -------------------------------------------------------------------

// Ages 0..3 only: a larger age indexes past the four tables, which the original does not check either.
DIFF_TEST(cTSCASBodyPartSystem_HasAgeName, 0xcf3280)
{
    std::mt19937 rng(0xcf3280);
    auto orig = ctx.Original<uint8_t(__thiscall *)(void *, const char *)>(0xcf3280);
    const VTable vt = CopyVTable(ctx);
    Env env(ctx);
    int found = 0;
    for (int i = 0; i < 2000; ++i) {
        const Case c(rng);
        const char *name = kRandomName(rng);
        Compare(ctx, "HasAgeName", c.sc, vt, [&](World &w, bool original) -> uint64_t {
            Tables tables(w, c.sc, c.seed);
            const uint8_t r = original ? orig(w.S(), name) : static_cast<uint8_t>(w.S()->HasAgeName(name));
            found += r;
            return tables.State() * 257 + r;
        });
    }
    if (found == 0) ctx.Fail("HasAgeName: no name was found");
}

DIFF_TEST(cTSCASBodyPartSystem_EraseAgeName, 0xcf6ee0)
{
    auto orig = ctx.Original<void(__thiscall *)(void *, const char *)>(0xcf6ee0);
    const char *name = nullptr;
    CheckState(ctx, "EraseAgeName", CopyVTable(ctx), 2000, [&](Scenario &, std::mt19937 &rng, int) { name = kRandomName(rng); },
               [&](World &w, bool original) -> uint8_t {
                   if (original) orig(w.S(), name);
                   else w.S()->EraseAgeName(name);
                   return 0;
               });
}

// ---- Snapshots (slots 12, 13) ---------------------------------------------------------------------------------------

namespace {

// The parts a species has (0xb605c0, ours too): the test's answer, by the species it is asked for.
uint32_t gPartsOfSpecies = 0;
uint32_t __cdecl F_PartsOfSpecies(uint32_t species, const void *options)
{
    gEvents.push_back({0xb605c0, species, Rel(options)});
    return gPartsOfSpecies;
}

VTable SnapVTable(const difftest::Context &ctx)
{
    VTable v = CopyVTable(ctx);
    v.slots[71] = reinterpret_cast<const void *>(&Slot71);
    v.slots[54] = reinterpret_cast<const void *>(&SlotBlock<54>);
    v.slots[74] = reinterpret_cast<const void *>(&SlotBlock<74>);
    v.slots[56] = reinterpret_cast<const void *>(&SlotBlock<56>);
    return v;
}

// Mostly an id the fixture's snapshots have (-2..3).
int32_t RandomId(std::mt19937 &rng) { return rng() % 4 == 0 ? static_cast<int32_t>(rng()) : static_cast<int32_t>(rng() % 6) - 2; }

} // namespace

DIFF_TEST(cTSCASBodyPartSystem_SaveSnapshot, 0xcf74c0)
{
    auto orig = ctx.Original<void(__thiscall *)(void *, int32_t)>(0xcf74c0);
    int32_t id = 0;
    CheckState(ctx, "SaveSnapshot", SnapVTable(ctx), 1500,
               [&](Scenario &sc, std::mt19937 &rng, int) {
                   PutAt<uint32_t>(sc, 0x118, rng() % 3 == 0 ? static_cast<uint32_t>(rng()) : rng() % 6);
                   id = RandomId(rng);
               },
               [&](World &w, bool original) -> uint8_t {
                   if (original) orig(w.S(), id);
                   else w.S()->SaveSnapshot(id);
                   return 0;
               });
}

DIFF_TEST(cTSCASBodyPartSystem_RestoreSnapshot, 0xcf73e0)
{
    auto orig = ctx.Original<uint8_t(__thiscall *)(void *, int32_t)>(0xcf73e0);
    int32_t id = 0;
    shape::StandIn parts(0xb605c0, &nTSCASCore::PartsOfSpecies, &F_PartsOfSpecies);
    CheckState(ctx, "RestoreSnapshot", SnapVTable(ctx), 1500,
               [&](Scenario &, std::mt19937 &rng, int) {
                   id = RandomId(rng);
                   gPartsOfSpecies = rng() % 4 ? 0x3fcau : static_cast<uint32_t>(rng());
               },
               [&](World &w, bool original) -> uint8_t {
                   return original ? orig(w.S(), id) : static_cast<uint8_t>(w.S()->RestoreSnapshot(id));
               });
}

// ---- The age (slot 71) ----------------------------------------------------------------------------------------------

DIFF_TEST(cTSCASBodyPartSystem_SetAge, 0xcf85e0)
{
    auto orig = ctx.Original<void(__thiscall *)(void *, uint32_t)>(0xcf85e0);
    auto mapAge = ctx.Original<uint32_t(__cdecl *)(uint32_t)>(0xb5b700);
    VTable vt = CopyVTable(ctx);
    vt.slots[10] = reinterpret_cast<const void *>(&SlotVoid<10>);
    vt.slots[9] = reinterpret_cast<const void *>(&SlotVoid<9>);
    shape::StandIn s1(0xce9690, &System::ResetKeys, &F_ce9690);
    shape::StandIn s2(0xcf8fd0, &System::InitCategoryLists, &F_cf8fd0);
    shape::StandIn s3(0xcf9340, &System::InitTargetSurfaceNames, &F_cf9340);
    uint32_t code = 0;
    shape::StandIn parts(0xb605c0, &nTSCASCore::PartsOfSpecies, &F_PartsOfSpecies);
    CheckState(ctx, "SetAge", vt, 2000,
               [&](Scenario &sc, std::mt19937 &rng, int) {
                   static const uint32_t kCodes[] = {0, 1, 2, 4, 8, 0x10, 0x20, 0x40, 0x80, 3, 0x100};
                   code = rng() % 4 == 0 ? static_cast<uint32_t>(rng()) : kCodes[rng() % 11];
                   const uint32_t age = mapAge(rng() % 2 ? code : kCodes[rng() % 5]); // the same age about half of the time
                   PutAt<uint32_t>(sc, 0x118, age % 4);
                   gPartsOfSpecies = rng() % 4 ? 0x3fcau : static_cast<uint32_t>(rng());
               },
               [&](World &w, bool original) -> uint8_t {
                   if (original) orig(w.S(), code);
                   else w.S()->SetAge(code);
                   return 0;
               });
}

// ---- Face-0 slot 13: the morph-record purge -------------------------------------------------------------------------

DIFF_TEST(cTSCASBodyPartSystem_RemoveMorphRecords, 0xcf6ff0)
{
    auto orig = ctx.Original<void(__thiscall *)(void *)>(0xcf6ff0);
    CheckState(ctx, "RemoveMorphRecords", CopyVTable(ctx), 2000,
               [&](Scenario &sc, std::mt19937 &rng, int) {
                   if (rng() % 3 == 0) sc.stack = RandomSpecs(rng, 10);
                   static const int kKinds[] = {0, 1, 2, 7, 3, 5, 6, 8};
                   for (auto &s : sc.stack)
                       if (rng() % 2) s.kind = kKinds[rng() % 8];
                   if (rng() % 4 == 0) for (auto &s : sc.stack) s.kind = kKinds[rng() % 4]; // all removed
                   if (rng() % 6 == 0) for (auto &s : sc.stack) s.kind = kKinds[4 + rng() % 4]; // none removed
                   if (!sc.stack.empty() && rng() % 3 == 0) sc.stack.back().items = 2; // items carried along by the assignment
               },
               [&](World &w, bool original) -> uint8_t {
                   if (original) orig(w.full);
                   else nTSCASCore::cTSCASBodyPartSystemAdapters::RemoveMorphRecords(SystemOf(w), nullptr);
                   return 0;
               });
}

// ---- What is kept of a part ------------------------------------------------------------------------------------------

DIFF_TEST(cTSCASBodyPartSystem_ForgetRegionGroup, 0xce9530)
{
    auto orig = ctx.Original<void(__thiscall *)(void *)>(0xce9530);
    CheckState(ctx, "ForgetRegionGroup", CopyVTable(ctx), 500, kNothing, [&](World &w, bool original) -> uint8_t {
        if (original) orig(w.full);
        else SystemOf(w)->ForgetRegionGroup();
        return 0;
    });
}

DIFF_TEST(cTSCASBodyPartSystem_ClearPartMeshes, 0xcebb70)
{
    auto orig = ctx.Original<void(__thiscall *)(void *)>(0xcebb70);
    CheckState(ctx, "ClearPartMeshes", CopyVTable(ctx), 500, kNothing, [&](World &w, bool original) -> uint8_t {
        if (original) orig(w.full);
        else SystemOf(w)->ClearPartMeshes();
        return 0;
    });
}

// With containers missing too (null, as before the constructor makes them).
DIFF_TEST(cTSCASBodyPartSystem_ForgetParts, 0xcf69a0)
{
    auto orig = ctx.Original<void(__thiscall *)(void *, uint32_t)>(0xcf69a0);
    uint32_t id = 0, missing = 0;
    CheckState(ctx, "ForgetParts", CopyVTable(ctx), 3000,
               [&](Scenario &, std::mt19937 &rng, int) {
                   id = rng() % 5 + (rng() % 8 == 0 ? 0x80u << rng() % 2 : 0u); // only the low byte counts
                   missing = rng() % 4 == 0 ? static_cast<uint32_t>(rng() % 16) : 0;
               },
               [&](World &w, bool original) -> uint8_t {
                   Iface &s = *w.S();
                   const auto kept = std::make_tuple(s.mRegionMasks, s.mShapes, s.mActiveRegions, s.mMeshes);
                   if (missing & 1) s.mRegionMasks = nullptr;
                   if (missing & 2) s.mShapes = nullptr;
                   if (missing & 4) s.mActiveRegions = nullptr;
                   if (missing & 8) s.mMeshes = nullptr;
                   if (original) orig(w.full, id);
                   else SystemOf(w)->ForgetParts(id);
                   std::tie(s.mRegionMasks, s.mShapes, s.mActiveRegions, s.mMeshes) = kept;
                   return 0;
               });
}

DIFF_TEST(cTSCASBodyPartSystem_UpdateCategoryMask, 0xcf8670)
{
    auto orig = ctx.Original<void(__thiscall *)(void *)>(0xcf8670);
    shape::StandIn parts(0xb605c0, &nTSCASCore::PartsOfSpecies, &F_PartsOfSpecies);
    CheckState(ctx, "UpdateCategoryMask", CopyVTable(ctx), 3000,
               [&](Scenario &sc, std::mt19937 &rng, int) {
                   const auto mask = [&] { // the categories of ids 1 to 4 (0xb5fd30), some of them
                       uint32_t m = static_cast<uint32_t>(rng()) & 0xffff0000u;
                       for (const uint32_t bit : {0x2u, 0x8u, 0x280u, 0x3d40u, 0x80u, 0x100u, 0x1u}) if (rng() % 2) m |= bit;
                       return m;
                   };
                   const uint32_t before = mask();
                   gPartsOfSpecies = rng() % 6 == 0 ? before : mask();
                   PutAt<uint32_t>(sc, 0x11c, before);
               },
               [&](World &w, bool original) -> uint8_t {
                   if (original) orig(w.full);
                   else SystemOf(w)->UpdateCategoryMask();
                   return 0;
               });
}
