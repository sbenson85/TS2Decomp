// Differential tests for what cEdithLanguage (src/ts/cEdithLanguage.h) knows of nodes, constants, variables and the
// described objects: slots 8, 9 and 11 to 17 and the helper 0x465800. Its life: tests/ts_edith_language.cpp.
//
// Every slot is called on a language of its own side through that side's table. The node, the simulation service, the
// object table and the selectors are recording fakes, so the calls and their order are compared too.
#include "difftest.h"
#include "fuzz_helpers.h"
#include "game/game.h"
#include "shape.h"
#include "ts/cEdithLanguage.h"
#include "ts_services_fixture.h"

#include <cstring>
#include <random>
#include <string>

using namespace svcfx;

namespace {
using Language = cEdithLanguage;

// A language of either side, each in a world of its own fakes.
struct Languages {
    difftest::Context &ctx;
    AllocatorScope allocator;
    void *language[2];

    explicit Languages(difftest::Context &itsContext) : ctx(itsContext)
    {
        ResetAll();
        language[0] = ctx.Original<void *(__cdecl *)()>(0x449d30)();
        language[1] = Language::Create();
    }
    ~Languages()
    {
        for (void *one : language) CallSlot<void *>(one, 18, 1u);
    }
    template <class R, class... A> static R CallSlot(void *object, unsigned slot, A... args)
    {
        return reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(object))[slot])(object, args...);
    }
    // Runs `call(language)`, which gives what it saw as a Blob, on both sides and compares that and the fakes' calls.
    template <class Call, class Describe> bool Compare(Call call, Describe describe)
    {
        Blob seen[2];
        for (int side = 0; side < 2; ++side) {
            gEv.clear();
            seen[side] = call(language[side]);
            seen[side].insert(seen[side].end(), gEv.begin(), gEv.end());
        }
        ++ctx.cases;
        if (seen[0] == seen[1]) return true;
        size_t at = 0;
        while (at < seen[0].size() && at < seen[1].size() && seen[0][at] == seen[1][at]) ++at;
        ctx.Fail("%s differs at word %zu: original %x, ours %x", describe().c_str(), at, at < seen[0].size() ? seen[0][at] : ~0u,
                 at < seen[1].size() ? seen[1][at] : ~0u);
        return false;
    }
};

// A game cell for the length of a test.
struct Cell {
    uint32_t *const at;
    const uint32_t was;
    explicit Cell(uint32_t rva) : at(GameAddress<uint32_t>(rva)), was(*at) {}
    ~Cell() { *at = was; }
    Cell(const Cell &) = delete;
    Cell &operator=(const Cell &) = delete;
};

// ---- the node: F(1), an operand block of its own that slot 15 copies ----
alignas(4) uint8_t gOperands[0x18];
uint32_t gOpcode;

void MakeNode()
{
    F(1).Set(3, "", 0, [](Obj *, uint32_t *) { return 0x7bcd0000u | gOpcode; }); // 16 bits are the answer
    F(1).Set(15, "p", 0, [](Obj *, uint32_t *args) {
        std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), gOperands, sizeof gOperands);
        return args[0];
    });
}
Blob AskNode(void *language, unsigned slot) { return {Languages::CallSlot<bool>(language, slot, static_cast<void *>(&F(1)))}; }

// ---- the simulation service: F(0) with the game's kinds of tree ids (src/simantics/cTSBehavior.cpp) ----
uint32_t gBase[4];
bool gKnowsNone; // every id is of an unknown kind

void MakeService()
{
    // Only the low 16 bits of an id and of a kind are given: 0x449dde and 0x449f3e push what else the register held.
    F(0).Set(61, "x", 0, [](Obj *, uint32_t *args) {
        const uint16_t id = static_cast<uint16_t>(args[0]);
        Ev(id);
        const uint32_t kind = gKnowsNone ? 4u : id >= 0x100 && id < 0x1000 ? 1u : id >= 0x1000 && id < 0x2000 ? 2u : id >= 0x2000 && id < 0x2711 ? 3u : 0u;
        return 0x6abc0000u | kind;
    });
    F(0).Set(56, "x", 0, [](Obj *, uint32_t *args) {
        const uint16_t kind = static_cast<uint16_t>(args[0]);
        Ev(kind);
        return 0x5abc0000u | gBase[kind & 3];
    });
    gBase[0] = 0, gBase[1] = 0x100, gBase[2] = 0x1000, gBase[3] = 0x2000;
    gKnowsNone = false;
}
} // namespace

DIFF_TEST(EdithLanguage_CheckNode, 0x44ad90) // and 0x465800
{
    Languages languages(ctx);
    MakeNode();
    std::mt19937 rng(8 + *fuzz::Seeds(1).begin());
    uint32_t answers[2] = {};
    const auto check = [&] {
        return languages.Compare(
            [&](void *language) {
                const Blob answer = AskNode(language, 8);
                ++answers[answer[0] & 1];
                return answer;
            },
            [] { return "CheckNode, opcode " + std::to_string(gOpcode) + ", operand " + std::to_string(gOperands[4]); });
    };
    // Every opcode with every value of each byte a primitive's operands are asked for, the others at random.
    for (uint32_t opcode = 0; opcode < 0x88; ++opcode) {
        for (uint32_t byte : {4u, 5u, 8u, 9u, 0xbu}) {
            for (uint32_t value = 0; value < 256; ++value) {
                gOpcode = opcode;
                for (uint8_t &operand : gOperands) operand = static_cast<uint8_t>(rng());
                gOperands[byte] = static_cast<uint8_t>(value);
                if (byte == 4) gOperands[5] = value % 3 == 2 ? 0xff : 0; // the 16-bit ones: small, and some negative
                if (!check()) return;
                if (byte == 0xb && opcode == 0x24) { // the dialogs' four kinds against the flag
                    gOperands[9] = static_cast<uint8_t>(value >> 1 & 0xf);
                    if (!check()) return;
                }
            }
        }
    }
    for (uint32_t opcode : {0x8000u, 0x8001u, 0xffffu, 0x100u, 0x1002u, 0x7fffu}) {
        gOpcode = opcode;
        if (!check()) return;
    }
    fuzz::RequireOccurred(ctx, "a node that always succeeds", answers[1], 1000);
    fuzz::RequireOccurred(ctx, "a node that can fail", answers[0], 1000);
}

DIFF_TEST(EdithLanguage_TurnSucceeds, 0x465800)
{
    const auto original = ctx.Original<bool(__cdecl *)(uint32_t)>(0x465800);
    for (uint32_t what = 0; what < 0x10000; ++what) {
        ++ctx.cases;
        if (original(0xabc0000 | what) != Language::DoesTurnAlwaysSucceed(static_cast<uint16_t>(what))) return ctx.Fail("turn %x", what);
    }
}

DIFF_TEST(EdithLanguage_CanNodeTakeTime, 0x44afb0)
{
    Languages languages(ctx);
    MakeNode();
    for (gOpcode = 0; gOpcode < 0x10000; ++gOpcode) {
        const auto ask = [](void *language) { return AskNode(language, 9); };
        if (!languages.Compare(ask, [] { return "CanNodeTakeTime, opcode " + std::to_string(gOpcode); })) return;
    }
}

DIFF_TEST(EdithLanguage_DecodeConstants, 0x449e40) // and 0x449ea0
{
    Languages languages(ctx);
    for (uint32_t id = 0; id < 0x10000; ++id) {
        for (uint32_t above : {0u, 0xffff0000u}) { // a caller may hand the id on sign-extended
            const auto constant = [&](void *language) {
                uint16_t table = 0x5e5e;
                int32_t index = 0x5e5e5e5e;
                const bool known = Languages::CallSlot<bool>(language, 11, id | above, &table, &index);
                return Blob{known, table, static_cast<uint32_t>(index)};
            };
            const auto temp = [&](void *language) {
                uint16_t table = 0x5e5e, which = 0x5e5e;
                const bool known = Languages::CallSlot<bool>(language, 13, id | above, &table, &which);
                return Blob{known, table, which};
            };
            if (!languages.Compare(constant, [&] { return "DecodeBconConst " + std::to_string(id); })) return;
            if (!languages.Compare(temp, [&] { return "DecodeBconTemp " + std::to_string(id); })) return;
        }
    }
}

DIFF_TEST(EdithLanguage_EncodeConstants, 0x449da0) // and 0x449f00
{
    const Cell service(0x10cc290);
    Languages languages(ctx);
    MakeService();
    *service.at = P(&F(0));
    uint64_t encoded = 0;
    const auto check = [&](uint32_t table, uint32_t index) {
        for (unsigned slot : {12u, 14u}) {
            const auto encode = [&](void *language) {
                uint16_t id = 0x5e5e;
                const bool fits = Languages::CallSlot<bool>(language, slot, table, index, &id);
                encoded += fits;
                return Blob{fits, id};
            };
            if (!languages.Compare(encode, [&] { return "Encode, slot " + std::to_string(slot) + ", table " + std::to_string(table) +
                                                        ", index " + std::to_string(index); }))
                return false;
        }
        return true;
    };
    for (uint32_t table = 0; table < 0x3000; ++table)
        for (uint32_t index : {0u, 5u, 0x7fu, 0x80u, 0xffffffffu, 0x10003u})
            if (!check(table, index)) return;
    for (uint32_t table : {0x100u, 0x1041u, 0x207fu, 0xffff1003u})
        for (uint32_t index = 0; index < 0x120; ++index)
            if (!check(table, index)) return;
    // Bases above the table's id: the number is negative, which is taken.
    for (uint32_t base : {0x150u, 0x1100u, 0x2300u}) {
        gBase[1] = gBase[2] = gBase[3] = base;
        for (uint32_t table = 0x100; table < 0x2400; table += 7)
            if (!check(table, table & 0x7f)) return;
    }
    gKnowsNone = true;
    check(0x1000, 1);
    fuzz::RequireOccurred(ctx, "a constant fits", encoded, 1000);
}

DIFF_TEST(EdithLanguage_ValueStringSets, 0x449f90)
{
    Languages languages(ctx);
    uint64_t named = 0;
    for (uint32_t owner = 0; owner < 0x44; ++owner) {
        for (uint32_t index = 0; index < 0x140; ++index) {
            const uint32_t high = owner + index & 1 ? 0xffff0000u : 0; // 16 bits of both count
            const auto ask = [&](void *language) {
                const uint32_t set = Languages::CallSlot<uint32_t>(language, 15, high | owner, high | index, 0x1111u, 0x2222u);
                named += set != 0;
                return Blob{set};
            };
            if (!languages.Compare(ask, [&] { return "GetValueStringSet " + std::to_string(owner) + ", " + std::to_string(index); })) return;
        }
    }
    for (uint32_t owner : {3u, 6u, 0x12u, 0x15u, 0xffffu, 0x8003u}) {
        for (uint32_t index : {0xffffu, 0x8014u, 0xff28u, 0x7fffu}) {
            const auto ask = [&](void *language) { return Blob{Languages::CallSlot<uint32_t>(language, 15, owner, index, 0u, 0u)}; };
            if (!languages.Compare(ask, [&] { return "GetValueStringSet " + std::to_string(owner) + ", " + std::to_string(index); })) return;
        }
    }
    fuzz::RequireOccurred(ctx, "a variable with named values", named, 60);
}

DIFF_TEST(EdithLanguage_DescribedObjects, 0x44b0b0) // and 0x44b100
{
    const Cell globals(0x10cc288), object(0x10da958), stackObject(0x10da954);
    Languages languages(ctx);
    // F(2) and F(3) are objects with the ids 2 and 3; the table knows them and no other.
    for (unsigned i : {2u, 3u}) F(i).Set(28, "", i);
    F(4).Set(14, "d", 0, [](Obj *, uint32_t *args) { return args[0] == 2 || args[0] == 3 ? P(&F(args[0])) : 0u; });
    F(5).Set(24, "", &F(4));
    *globals.at = P(&F(5));
    for (unsigned slot : {16u, 17u}) {
        for (uint32_t held : {0u, 2u, 3u}) {
            for (uint32_t guid : {0u, 2u, 3u, 9u}) {
                const auto set = [&](void *language) {
                    *object.at = *stackObject.at = held ? P(&F(held)) : 0;
                    Languages::CallSlot<void>(language, slot, guid);
                    return Blob{Norm(*object.at), Norm(*stackObject.at)};
                };
                languages.Compare(set, [&] { return "slot " + std::to_string(slot) + ", " + std::to_string(held) + " to " + std::to_string(guid); });
            }
        }
    }
}
