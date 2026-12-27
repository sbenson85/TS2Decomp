// Differential tests for nGZSceneDBAnim::cIKChain's small face slots (6..19, 23, 26..34, 45..50; lane 261118n, row
// AN-3g), each through the chain's own face vtable copy (tests/sg_ik_fixture.h). The object's slots:
// tests/sg_ik_chain_object.cpp.
#include "sg_ik_fixture.h"

#include <cstring>

namespace {

using namespace ikfx;

constexpr uint32_t kChainTags[] = {0xfb5b3383u, 0xe9c7f1adu};

uint32_t DrawChainTag(std::mt19937 &rng)
{
    const unsigned pick = rng() % 5;
    if (pick < 2) return kChainTags[pick];
    if (pick == 2) return kChainTags[rng() % 2] ^ (1u << (rng() % 32));
    return DrawWord(rng);
}
uint32_t DrawChainValue(std::mt19937 &rng, const uint32_t *words)
{
    const unsigned pick = rng() % 5;
    if (pick < 2) return words[rng() % 10];
    if (pick == 2) return words[rng() % 10] ^ (1u << (rng() % 32));
    if (pick == 3) return rng() % 3; // the flag words the targets' slot 15 gives
    return DrawWord(rng);
}

// A scripted slot 23 (both sides alike) for the scripted counts: target i's fake, logged.
uint32_t __fastcall ScriptedAt(void *, void *, uint32_t i)
{
    Ev(0x77850000u), Ev(i);
    return P(TargetFake(i));
}

// A name whose vtable is not cRZString's (the text slots): its slot 5 (ToChar) logged and answering a text of its own,
// so a read that skips the string's own vtable shows.
void *gNameVt[8];
const char *__fastcall NameToChar(void *self, void *)
{
    Ev(0x77860000u), Ev(Rec(P(self)));
    return gText + 0x300;
}

// Every small slot: its arguments drawn (a name of 0..20 characters; a word; a value and a tag worth comparing; an
// index in range; a target in the vector or not), the chain drawn, own slots 23 and 47 wrapped or scripted (a count of
// 2^31 or more, its targets cycled, one of them answering true), allocations failed and the owner's slot 6 thrown.
void TestChainSlot(difftest::Context &ctx, unsigned slot, const char *test)
{
    Scope scope;
    static const char *const names[] = {"none / false / short", "some / true / long", "throws or alloc fails",
                                        "a scripted count",     "other"};
    Paths<std::size(names)> paths{names};
    const bool named = slot >= 8 && slot <= 13, crcs = slot >= 14 && slot <= 19, text = slot >= 26 && slot <= 34;
    const bool loops = slot >= 46 && slot <= 50 && slot != 47;
    for (uint32_t seed = 0; seed < 700; ++seed) {
        std::mt19937 rng(seed * 37 + slot);
        ChainDraw d;
        d.Draw(rng);
        if ((slot == 49 || slot == 50) && rng() % 2) d.words[7] = rng() % 2 ? 0 : Drawn(DrawWord(rng) | 1);
        std::string name = DrawName(rng);
        const uint32_t word = DrawWord(rng), r6 = Drawn(rng()), tag = DrawChainTag(rng);
        uint32_t value = slot == 50 && rng() % 3 == 0 ? 1 : DrawChainValue(rng, d.words);
        const unsigned ownerPick = rng() % 3;
        const uint32_t throwAt = slot == 6 && rng() % 4 == 0 ? 1 : 0;
        const int failAt = named && rng() % 3 == 0 ? 1 + int(rng() % 3) : 0;
        if (failAt && name.size() <= 15 && rng() % 4) name = kNames[rng() % 2 ? 17 : 18];
        const uint32_t scriptedCount = rng() % 2 ? 0x80000000u + rng() % 3 : 0xffffffffu - rng() % 2;
        const unsigned answer = rng() % kTargetFakes; // the fake that answers true in a scripted case
        // Slot 46's target: one in the vector (most), a fake that is not, or a drawn word; slot 23's index in range.
        const unsigned tpick = rng() % 4;
        const uint32_t index = d.count ? rng() % d.count : 0;
        // A scripted count: slot 46 reads the vector itself, so only with its target in it.
        const bool scripted = loops && rng() % 5 == 0 && (slot != 46 || (d.count && tpick < 2));
        if (slot == 23 && d.count == 0) d.count = 1;
        const bool ownVt = text && rng() % 4 == 0; // the read name's vtable not cRZString's
        Blob out[2];
        int how0 = 0;
        uint32_t got0 = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartChain();
            std::mt19937 fill(seed * 7 + 12);
            ChainTables(side);
            MakeVbt(0, kChainVbt, 0);
            Building([&] { LayChain(gChain, fill, 0, d); });
            if (ownVt) {
                for (void *&s : gNameVt) s = nullptr;
                gNameVt[5] = reinterpret_cast<void *>(&NameToChar);
                std::memcpy(gText + 0x300, "own_vtable", 11);
                PutP(gChain + ChainName(slot - 26), gNameVt);
            }
            gFakes[2].Set(6, "", r6);
            if (scripted) {
                gChainCount = scriptedCount;
                gChainVt[47] = reinterpret_cast<void *>(&ScriptedCount);
                gChainVt[23] = reinterpret_cast<void *>(&ScriptedAt);
                Fake &f = *TargetFake(answer);
                if (slot == 48) f.Set(28, "dd", 1);
                if (slot == 49) f.Set(29, "d", 1);
                if (slot == 50) f.Set(15, "", value);
            } else if (loops) {
                ChainWrap0<47>(), ChainWrap1<23>();
            }
            gThrowAt = throwAt;
            const char *const at = PutText(gText, sizeof(gText), name, 0);
            void *const owner = ownerPick == 0 ? nullptr : ownerPick == 1 ? static_cast<void *>(&gFakes[3]) : Ptr(word);
            const uint32_t first = Word(gChain + 0x134);
            void *const target = tpick < 2 && d.count ? Ptr(Word(Ptr(first + 4 * index)))
                                 : tpick == 2      ? static_cast<void *>(&gFakes[10])
                                                   : Ptr(word);
            ProbeData(0, gChain + 0x15c);
            Blob &b = out[side];
            uint32_t got = 0;
            const int how = Ended(b, [&] {
                gFailAt = failAt;
                switch (slot) {
                case 6: got = ChainCall(6); break;
                case 7: got = P(ChainCall<void *>(7, owner)); break;
                case 8: case 9: case 10: case 11: case 12: case 13: got = ChainCall(slot, at); break;
                case 14: case 15: case 16: case 17: case 18: case 19: got = ChainCall(slot, word); break;
                case 23: got = P(ChainCall<void *>(23, index)); break;
                case 45: got = P(ChainCall<void *>(45)); break;
                case 46: got = ChainCall(46, target); break;
                case 47: got = ChainCall(47); break;
                case 48: got = ChainCall<bool>(48, value, tag); break;
                case 49: got = ChainCall<bool>(49, value); break;
                case 50: got = ChainCall<bool>(50, value); break;
                default: got = P(ChainCall<const char *>(slot)); break;
                }
            });
            gProbe[0] = nullptr;
            // Slots 14..19 return what FromChar leaves in eax (the stand-in's drawn answer; no caller reads it): not compared.
            if (slot >= 14 && slot <= 19) got = 0;
            if (!side) how0 = how, got0 = got;
            // Slot 12's word: the original's swapped-name CRC register is only the result for a short name.
            // The slots returning a word (a CRC, a count, an index, a bool) compare it as it is, not through Rec (lane 261123p).
            const bool dataResult = slot == 6 || (slot >= 8 && slot <= 19) || (slot >= 46 && slot <= 50);
            if (slot != 12 || name.size() <= 15) b.push_back(dataResult ? got : Rec(got));
            if (text && how == 0) LogText(static_cast<const char *>(Ptr(got)));
            DumpChain(b, gChain);
            Events(b);
            EndSide(b);
        }
        if (how0) paths.Hit(2);
        else if (scripted) paths.Hit(3);
        else if (slot == 6) paths.Hit(d.owner < 0 ? 0 : 1);
        else if (slot == 7) paths.Hit(ownerPick == 0 ? 0 : ownerPick == 1 ? 1 : 4);
        else if (slot == 45) paths.Hit(d.ref ? 1 : 0);
        else if (slot == 46) paths.Hit(int32_t(got0) < 0 ? 0 : 1);
        else if (loops) paths.Hit(got0 & 0xff ? 1 : 0);
        else if (named) paths.Hit(name.size() > 15 ? 1 : 0);
        else if (text) paths.Hit(d.names[slot - 26].size() > 15 ? 1 : 0);
        else paths.Hit(4);
        if (slot != 6 && !named) paths.hits[2] = 40;
        if (!loops || slot == 46) paths.hits[3] = 40;
        if (slot != 7 && !(crcs || slot == 23 || slot == 47)) paths.hits[4] = 40;
        if (crcs || slot == 23 || slot == 47) paths.hits[0] = paths.hits[1] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], test, seed)) return;
    }
    paths.Check(ctx, test);
}
DIFF_TEST(IKChain_FaceOwnerSlot6, 0x9e83c0) { TestChainSlot(ctx, 6, "chain owner slot 6"); }
DIFF_TEST(IKChain_FaceSetOwner, 0x9e83e0) { TestChainSlot(ctx, 7, "chain set owner"); }
DIFF_TEST(IKChain_FaceSetName, 0x9e8620) { TestChainSlot(ctx, 8, "chain set name"); }
DIFF_TEST(IKChain_FaceSetName3, 0x9e8460) { TestChainSlot(ctx, 9, "chain set name 3"); }
DIFF_TEST(IKChain_FaceSetName5, 0x9e8530) { TestChainSlot(ctx, 10, "chain set name 5"); }
DIFF_TEST(IKChain_FaceSetName7, 0x9e87f0) { TestChainSlot(ctx, 11, "chain set name 7"); }
DIFF_TEST(IKChain_FaceSetName8, 0x9e86f0) { TestChainSlot(ctx, 12, "chain set name 8"); }
DIFF_TEST(IKChain_FaceSetName9, 0x9e85f0) { TestChainSlot(ctx, 13, "chain set name 9"); }
DIFF_TEST(IKChain_FaceSetNameCrc, 0x9e8690) { TestChainSlot(ctx, 14, "chain set name crc"); }
DIFF_TEST(IKChain_FaceSetSwappedNameCrc, 0x9e86c0) { TestChainSlot(ctx, 15, "chain set swapped name crc"); }
DIFF_TEST(IKChain_FaceSetName3Crc, 0x9e8400) { TestChainSlot(ctx, 16, "chain set name 3 crc"); }
DIFF_TEST(IKChain_FaceSetName5Crc, 0x9e84d0) { TestChainSlot(ctx, 17, "chain set name 5 crc"); }
DIFF_TEST(IKChain_FaceSetSwappedName3Crc, 0x9e8430) { TestChainSlot(ctx, 18, "chain set swapped name 3 crc"); }
DIFF_TEST(IKChain_FaceSetSwappedName5Crc, 0x9e8500) { TestChainSlot(ctx, 19, "chain set swapped name 5 crc"); }
DIFF_TEST(IKChain_FaceTargetAt, 0x9e7e70) { TestChainSlot(ctx, 23, "chain target at"); }
DIFF_TEST(IKChain_FaceName, 0x9e7f10) { TestChainSlot(ctx, 26, "chain name"); }
DIFF_TEST(IKChain_FaceSwappedName, 0x9e7f30) { TestChainSlot(ctx, 27, "chain swapped name"); }
DIFF_TEST(IKChain_FaceName3, 0x9e7cf0) { TestChainSlot(ctx, 28, "chain name 3"); }
DIFF_TEST(IKChain_FaceSwappedName3, 0x9e7d10) { TestChainSlot(ctx, 29, "chain swapped name 3"); }
DIFF_TEST(IKChain_FaceName5, 0x9e7db0) { TestChainSlot(ctx, 30, "chain name 5"); }
DIFF_TEST(IKChain_FaceSwappedName5, 0x9e7dd0) { TestChainSlot(ctx, 31, "chain swapped name 5"); }
DIFF_TEST(IKChain_FaceName7, 0x9e8860) { TestChainSlot(ctx, 32, "chain name 7"); }
DIFF_TEST(IKChain_FaceName8, 0x9e8830) { TestChainSlot(ctx, 33, "chain name 8"); }
DIFF_TEST(IKChain_FaceName9, 0x9e7ea0) { TestChainSlot(ctx, 34, "chain name 9"); }
DIFF_TEST(IKChain_FaceRef, 0x9e7e60) { TestChainSlot(ctx, 45, "chain ref"); }
DIFF_TEST(IKChain_FaceIndexOf, 0x9e7ec0) { TestChainSlot(ctx, 46, "chain index of"); }
DIFF_TEST(IKChain_FaceFindTagged, 0x9e8930) { TestChainSlot(ctx, 48, "chain find tagged"); }
DIFF_TEST(IKChain_FaceAnyTargetAccepts, 0x9e89d0) { TestChainSlot(ctx, 49, "chain any target accepts"); }
DIFF_TEST(IKChain_FaceContainsValue, 0x9e7d30) { TestChainSlot(ctx, 50, "chain contains value"); }

// ---- Count (slot 47): begin and end words drawn freely (a difference of 2^31 or more, unaligned), never read ----
DIFF_TEST(IKChain_FaceCount, 0x9e7f50)
{
    Scope scope;
    static const char *const names[] = {"aligned", "unaligned", "end before begin", "2^31 apart or more"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t begin = rng(), pick = rng() % 4;
        const uint32_t delta = pick == 0 ? 4 * (rng() % 50) : pick == 1 ? 4 * (rng() % 50) + 1 + rng() % 3
                             : pick == 2 ? 0u - 4 * (1 + rng() % 50) - rng() % 4 : 0x80000000u + rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartChain();
            ChainTables(side);
            MakeVbt(0, kChainVbt, 0);
            ChainDraw d;
            std::mt19937 draw(seed + 1), fill(seed * 7 + 13);
            d.Draw(draw);
            d.count = d.room = 0;
            Building([&] { LayChain(gChain, fill, 0, d); });
            Put(gChain + 0x134, Drawn(begin)), Put(gChain + 0x138, Drawn(begin + delta));
            Blob &b = out[side];
            uint32_t got = 0;
            Ended(b, [&] { got = ChainCall(47); });
            b.push_back(got);
            Events(b);
            EndSide(b);
        }
        paths.Hit(pick);
        if (!svcfx::Same(ctx, out[0], out[1], "chain count", seed)) return;
    }
    paths.Check(ctx, "chain count");
}

} // namespace
