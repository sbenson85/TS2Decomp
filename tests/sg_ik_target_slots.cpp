// Differential tests for nGZSceneDBAnim::cIKTarget's small face slots (6..18, 28, 29), cIKTargetConstProxy (Construct,
// QueryInterface, OwnerRecord, Matches, Accepts) and cIKChainConstProxy's Construct (lane 261118n, row AN-3f). Each runs
// through the class's own vtable copy (tests/sg_ik_fixture.h).
#include "sg_ik_fixture.h"

namespace {

using namespace ikfx;

constexpr uint32_t kTags[] = {0x9b5b3506u, 0xfb5b3383u, 0xe9c7f1a6u};

uint32_t DrawTag(std::mt19937 &rng)
{
    const unsigned pick = rng() % 6;
    if (pick < 3) return kTags[pick];
    if (pick == 3) return Drawn(kTags[rng() % 3] ^ (1u << (rng() % 32))); // one bit off
    return DrawWord(rng);
}
// A value worth comparing with these CRC words: one of them, one bit off one of them, or drawn.
uint32_t DrawValue(std::mt19937 &rng, const uint32_t *crc, unsigned n)
{
    const unsigned pick = rng() % 4;
    if (pick < 2) return crc[rng() % n];
    if (pick == 2) return Drawn(crc[rng() % n] ^ (1u << (rng() % 32)));
    return DrawWord(rng);
}

// ---- the face's small slots ----
void TestFaceSlot(difftest::Context &ctx, unsigned slot, const char *test)
{
    Scope scope;
    static const char *const names[] = {"no owner / false / short", "owner / true / long", "throws or alloc fails",
                                        "other"};
    Paths<std::size(names)> paths{names};
    const bool named = slot >= 9 && slot <= 13, compare = slot == 28 || slot == 29;
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed * 31 + slot);
        TargetDraw d;
        d.Draw(rng);
        if (slot == 29 && rng() % 2) d.flag = 0;
        std::string text = DrawName(rng);
        const uint32_t word = DrawWord(rng), r6 = Drawn(rng()), tag = DrawTag(rng), value = DrawValue(rng, d.crc, 6);
        const unsigned ownerPick = rng() % 3;
        const uint32_t throwAt = slot == 6 && rng() % 4 == 0 ? 1 : 0;
        const int failAt = named && rng() % 3 == 0 ? 1 + int(rng() % 3) : 0;
        // A failed allocation needs one: most of those cases take a name past the short buffer.
        if (failAt && text.size() <= 15 && rng() % 4) text = kNames[rng() % 2 ? 17 : 18];
        Blob out[2];
        int how0 = 0;
        uint32_t got0 = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartIK();
            std::mt19937 fill(seed * 7 + 6);
            TargetTables(side);
            MakeVbt(0, kTargetVbt, 0);
            Building([&] { LayTarget(gTarget, fill, 0, d); });
            gFakes[2].Set(6, "", r6);
            gThrowAt = throwAt;
            const char *const at = PutText(gText, sizeof(gText), text, 0);
            void *const owner = ownerPick == 0 ? nullptr : ownerPick == 1 ? static_cast<void *>(&gFakes[3]) : Ptr(word);
            ProbeData(0, gTarget + 0x10);
            Blob &b = out[side];
            uint32_t got = 0;
            const int how = Ended(b, [&] {
                gFailAt = failAt;
                switch (slot) {
                case 6: got = FaceCall(6); break;
                case 7: got = P(FaceCall<void *>(7, owner)); break;
                case 8: got = FaceCall(8, word); break;
                case 9: case 10: case 11: case 12: case 13: got = FaceCall(slot, at); break;
                case 14: got = P(FaceCall<void *>(14)); break;
                case 15: got = FaceCall(15); break;
                case 16: case 17: case 18: got = P(FaceCall<const char *>(slot)); break;
                case 28: got = FaceCall<bool>(28, value, tag); break;
                case 29: got = FaceCall<bool>(29, value); break;
                }
            });
            gProbe[0] = nullptr;
            if (!side) how0 = how, got0 = got;
            // The slots returning a word (the owner slot's scripted word, a flag, a name's CRC, a bool) compare it as it is: a CRC
            // that equals a live block's address on one side only would become a record there (lane 261123p).
            const bool dataResult = slot == 6 || (slot >= 8 && slot <= 13) || slot == 15 || compare;
            b.push_back(dataResult ? got : Rec(got));
            if (slot >= 16 && slot <= 18 && how == 0) LogText(static_cast<const char *>(Ptr(got)));
            DumpTarget(b, gTarget);
            Events(b);
            EndSide(b);
        }
        if (how0) paths.Hit(2);
        else if (slot == 6 || slot == 14) paths.Hit(d.owner < 0 ? 0 : 1);
        else if (slot == 7) paths.Hit(ownerPick == 0 ? 0 : ownerPick == 1 ? 1 : 3);
        else if (compare) paths.Hit(got0 ? 1 : 0);
        else if (named) paths.Hit(text.size() > 15 ? 1 : 0);
        else paths.Hit(3);
        if (slot != 6 && !named) paths.hits[2] = 40;
        if (slot != 7) paths.hits[3] = 40;
        if (slot == 7 || slot == 8 || slot == 15 || (slot >= 16 && slot <= 18)) paths.hits[0] = paths.hits[1] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], test, seed)) return;
    }
    paths.Check(ctx, test);
}
DIFF_TEST(IKTarget_OwnerSlot6, 0x9e9350) { TestFaceSlot(ctx, 6, "target owner slot 6"); }
DIFF_TEST(IKTarget_SetOwner, 0x9e9430) { TestFaceSlot(ctx, 7, "target set owner"); }
DIFF_TEST(IKTarget_SetFlag, 0x9e94c0) { TestFaceSlot(ctx, 8, "target set flag"); }
DIFF_TEST(IKTarget_SetName, 0x9e9390) { TestFaceSlot(ctx, 9, "target set name"); }
DIFF_TEST(IKTarget_SetName3, 0x9e9480) { TestFaceSlot(ctx, 10, "target set name 3"); }
DIFF_TEST(IKTarget_SetName4, 0x9e9450) { TestFaceSlot(ctx, 11, "target set name 4"); }
DIFF_TEST(IKTarget_SetName5, 0x9e94e0) { TestFaceSlot(ctx, 12, "target set name 5"); }
DIFF_TEST(IKTarget_SetName6, 0x9e9400) { TestFaceSlot(ctx, 13, "target set name 6"); }
DIFF_TEST(IKTarget_Owner, 0x9e91d0) { TestFaceSlot(ctx, 14, "target owner"); }
DIFF_TEST(IKTarget_Flag, 0x9e9510) { TestFaceSlot(ctx, 15, "target flag"); }
DIFF_TEST(IKTarget_Name, 0x9e9130) { TestFaceSlot(ctx, 16, "target name"); }
DIFF_TEST(IKTarget_SwappedName, 0x9e9150) { TestFaceSlot(ctx, 17, "target swapped name"); }
DIFF_TEST(IKTarget_Name3, 0x9e9370) { TestFaceSlot(ctx, 18, "target name 3"); }
DIFF_TEST(IKTarget_Matches, 0x9e95f0) { TestFaceSlot(ctx, 28, "target matches"); }
DIFF_TEST(IKTarget_Accepts, 0x9e9640) { TestFaceSlot(ctx, 29, "target accepts"); }

// ---- the proxies' constructors ----
void TestProxyConstruct(difftest::Context &ctx, bool chain)
{
    using Fn = void *(__fastcall *)(void *, void *);
    const char *const test = chain ? "chain proxy construct" : "target proxy construct";
    const Fn fns[2] = {ctx.Original<Fn>(chain ? 0xa33020 : 0xa32dd0),
                       reinterpret_cast<Fn>(
                           const_cast<uint8_t *>(chain ? &nGZSceneDBAnim::AN_cIKChainConstProxy_Constructor
                                                       : &nGZSceneDBAnim::AN_cIKTargetConstProxy_Constructor))};
    Scope scope;
    for (uint32_t seed = 0; seed < 100; ++seed) {
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartIK();
            std::mt19937 fill(seed * 7 + chain);
            for (uint32_t i = 0; i < 0x40; i += 4) Put(gTarget + i, Drawn(fill()));
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] { result = fns[side](gTarget, nullptr); });
            b.push_back(Rec(P(result)));
            b.push_back(Rec(side ? vtpair::ToGame(Word(gTarget)) : Word(gTarget)));
            for (uint32_t i = 4; i < 0x40; i += 4) b.push_back(Rec(Word(gTarget + i)));
            Events(b);
            EndSide(b);
        }
        if (!svcfx::Same(ctx, out[0], out[1], test, seed)) return;
    }
}
DIFF_TEST(IKTargetConstProxy_Construct, 0xa32dd0) { TestProxyConstruct(ctx, false); }
DIFF_TEST(IKChainConstProxy_Construct, 0xa33020) { TestProxyConstruct(ctx, true); }

// ---- the target proxy's slots: a packed record at gTarget (its holder at gArea + 0x100, entries at gArea + 0x200) ----
void ProxyTables(int side)
{
    ClassVt<cIKTargetConstProxy>(1, kTargetProxyVt, 30, side);
}
template <class R = uint32_t, class... A> R ProxyCall(unsigned slot, A... a)
{
    using Fn = R(__fastcall *)(void *, void *, A...);
    return reinterpret_cast<Fn>(gVt[1][slot])(gTarget, nullptr, a...);
}

struct ProxyDraw {
    uint32_t words[0x10], crc[4], entries[0x30];
    uint16_t entry, record;
    uint8_t flag;
    void Draw(std::mt19937 &rng)
    {
        for (uint32_t &w : words) w = Drawn(rng());
        for (uint32_t &c : crc) c = DrawWord(rng);
        if (rng() % 3 == 0) crc[rng() % 4] = crc[rng() % 4];
        for (uint32_t &e : entries) e = DrawWord(rng);
        entry = uint16_t(rng() % 6 + (rng() % 4 == 0 ? 0x100u << (rng() % 8) : 0)); // its high byte read too
        record = uint16_t(rng() % 3 ? rng() % 8 : rng() % 2 ? 0xffff : rng());
        flag = uint8_t(rng() % 2 ? 0 : rng() % 3 ? 1 : rng());
    }
};
void LayProxy(const ProxyDraw &d)
{
    for (unsigned i = 0; i < 0x10; ++i) Put(gTarget + 4 * i, d.words[i]);
    PutP(gTarget, gVt[1]), PutP(gTarget + 4, gArea + 0x100);
    std::memcpy(gTarget + 8, &d.entry, 2), std::memcpy(gTarget + 0xa, &d.record, 2), gTarget[0xc] = d.flag;
    const uint32_t at[4] = {0x17, 0x1c, 0x21, 0x26};
    for (unsigned i = 0; i < 4; ++i) Put(gTarget + at[i], d.crc[i]);
    // The words after the two pointers as laid, at every byte offset (the CRC words and the 16-bit fields straddle them).
    for (unsigned k = 0; k < 4; ++k) DrawnBytes(gTarget + 8 + k, 0x38 - k);
    for (uint32_t i = 0; i < 0x80; i += 4) Put(gArea + 0x100 + i, Drawn(d.words[(i / 4) % 0x10] ^ i));
    // The entries' base: entry (low byte) lands in gArea + 0x200 (an entry past 0xff with its base moved back to match).
    PutP(gArea + 0x148, gArea + 0x200 - intptr_t(d.entry & 0xff00) * 28);
    for (unsigned i = 0; i < 0x30; ++i) Put(gArea + 0x200 + 4 * i, Drawn(d.entries[i]));
}

void TestProxySlot(difftest::Context &ctx, unsigned slot, const char *test)
{
    Scope scope;
    static const char *const names[] = {"false / riid out", "true / riid in", "other"};
    Paths<std::size(names)> paths{names};
    static const uint32_t iids[] = {0xbb11a53e, 1, 0x5b0aaa74, 0xeb2a8dfb, 0xeb2a8e03};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed * 31 + slot);
        ProxyDraw d;
        d.Draw(rng);
        const uint32_t tag = DrawTag(rng), value = DrawValue(rng, d.crc, 4);
        const unsigned iidPick = rng() % 6;
        const uint32_t riid = iidPick < 5 ? iids[iidPick] : rng();
        const bool noOut = rng() % 6 == 0;
        Blob out[2];
        uint32_t got0 = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartIK();
            ProxyTables(side);
            LayProxy(d);
            Put(gArea, 0x5e5e5e5e);
            if (slot == 0) Wrap0<1>();
            gProbe[0] = gArea;
            Blob &b = out[side];
            uint32_t got = 0;
            Ended(b, [&] {
                switch (slot) {
                case 0: got = ProxyCall<bool>(0, riid, noOut ? nullptr : reinterpret_cast<void **>(gArea)); break;
                case 14: got = ProxyCall(14); break;
                case 28: got = ProxyCall<bool>(28, value, tag); break;
                case 29: got = ProxyCall<bool>(29, value); break;
                }
            });
            gProbe[0] = nullptr;
            if (!side) got0 = got;
            b.push_back(got); // a bool, or the owner's record address: a word computed from the drawn ones, compared as it is
            b.push_back(Rec(Word(gArea)));
            for (uint32_t i = 0; i < 0x40; i += 4) b.push_back(Rec(Word(gTarget + i)));
            Events(b);
            EndSide(b);
        }
        if (slot == 0) paths.Hit(noOut || iidPick == 5 ? 0 : 1);
        else if (slot == 14) paths.Hit(2), paths.hits[0] = paths.hits[1] = 40;
        else paths.Hit(got0 ? 1 : 0);
        if (slot != 14) paths.hits[2] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], test, seed)) return;
    }
    paths.Check(ctx, test);
}
DIFF_TEST(IKTargetConstProxy_QueryInterface, 0xa32e50) { TestProxySlot(ctx, 0, "target proxy query"); }
DIFF_TEST(IKTargetConstProxy_OwnerRecord, 0xa32e10) { TestProxySlot(ctx, 14, "target proxy owner record"); }
DIFF_TEST(IKTargetConstProxy_Matches, 0xa32fb0) { TestProxySlot(ctx, 28, "target proxy matches"); }
DIFF_TEST(IKTargetConstProxy_Accepts, 0xa33000) { TestProxySlot(ctx, 29, "target proxy accepts"); }

} // namespace
