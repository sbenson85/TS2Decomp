// Differential tests for nGZSceneDBAnim::cAnimTarget's persistence (lane 261118m, row AN-3d): Read (face slot 3),
// GetTypeInfo (4) and Write (5). Layouts: tests/anim_events_fixture.h (evfx::target). The reader and writer are fake 0,
// the record's string fake 1; the face's calls of its own slots go to the target (the image's shared bodies, ours on our
// side where we have one), the decoy target or the self fake.
#include "anim_events_fixture.h"

namespace {

using namespace evfx;
using namespace evfx::target;

struct ProbeScope {
    ~ProbeScope() { gProbe[0] = gProbe[1] = nullptr; }
};

// ---- Read ----
uint32_t ReadInfo(Fake *self, unsigned, const uint32_t *a)
{
    uint8_t *const info = static_cast<uint8_t *>(Ptr(a[0]));
    Put(info, self->word[0]), Put(info + 4, self->word[1]), Put(info + 8, self->word[2]);
    return 0x1234;
}
// ReadString (the name): the case's text set through the name's own FromChar (or left).
uint32_t ReadName(Fake *self, unsigned, const uint32_t *a)
{
    if (self->word[3] < std::size(kNames)) static_cast<cRZString *>(Ptr(a[0]))->FromChar(kNames[self->word[3]]);
    return self->word[5];
}
// ReadUint32: the kind, the channel count, the chain count, then zeros.
inline uint32_t gReads[3], gReadAt = 0;
uint32_t ReadU32(Fake *, unsigned, const uint32_t *) { return gReadAt < 3 ? gReads[gReadAt++] : 0; }
// ReadObject (iid, &out): the next scripted channel or chain (by the iid), AddRef'd as a reader gives it.
inline std::mt19937 gItems;
uint32_t ReadObject(Fake *self, unsigned, const uint32_t *a)
{
    Fake *const item = a[0] == kIidChain ? ChainFake(gItems()) : ChannelFake(gItems());
    ++item->refs;
    PutP(Ptr(a[1]), item);
    return self->word[4];
}

uint32_t DrawCount(std::mt19937 &rng)
{
    switch (rng() % 8) {
    case 0: return 0;
    case 1: return 1;
    case 2: return 0x80000000u + rng() % 3;
    case 3: return 0xffffffffu;
    default: return 2 + rng() % 7;
    }
}

// Slot 3 is void (cIAnimTarget): the image leaves the last call's eax, which no caller reads (narrowed, lane 261210f).
DIFF_TEST(AnimTarget_Read, 0xa0e340)
{
    using Fn = void(__fastcall *)(void *, void *, void *);
    Scope scope;
    ProbeScope probes;
    static const char *const names[] = {"a record string", "no record string", "no channels", "many channels",
                                        "no chains", "many chains", "count 2^31 or more", "throws", "alloc fails",
                                        "real", "decoy", "self fake", "a name read"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        std::mt19937 rng(seed);
        unsigned count[2], room[2];
        DrawShape(rng, count[0], room[0]);
        DrawShape(rng, count[1], room[1]);
        const unsigned mode = rng() % 3;
        const bool record = rng() % 3 != 0;
        const uint32_t kind = rng() % 3 ? rng() % 8 : rng();
        const uint32_t reads[2] = {DrawCount(rng), DrawCount(rng)};
        const bool huge = reads[0] >= 0x80000000u || reads[1] >= 0x80000000u;
        const uint32_t itemSeed = rng(), typeId = rng(), version = rng() % 8, objResult = rng(), nameResult = rng();
        const uint32_t nameText = rng() % 4 ? rng() % std::size(kNames) : 0xff;
        const uint32_t throwAt = huge || rng() % 4 == 0 ? 1 + rng() % 40 : 0;
        const int failAt = rng() % 5 == 0 ? 1 + int(rng() % 3) : 0;
        const uint32_t adds[2] = {rng(), rng()}, tells[2] = {rng(), rng()};
        Blob out[2];
        int how0 = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartTarget(side);
            std::mt19937 fill(seed * 7 + 1);
            const void *const vbt = LayMode(mode, fill);
            LayTarget(gObj, fill, vbt, NameAt(fill()));
            LayItems(gObj + 0x34, fill, count[0], room[0], &ChannelFake);
            LayItems(gObj + 0x40, fill, count[1], room[1], &ChainFake);
            Fake &reader = gFakes[0], &string = gFakes[1];
            reader.word[0] = record ? P(&string) : 0, reader.word[1] = typeId, reader.word[2] = version;
            reader.word[3] = nameText, reader.word[4] = objResult, reader.word[5] = nameResult;
            reader.Set(26, "p", 0, &ReadInfo);
            reader.Set(22, "p", 0, &ReadName);
            reader.Set(10, "", 0, &ReadU32);
            reader.Set(25, "dp", 0, &ReadObject);
            gReads[0] = kind, gReads[1] = reads[0], gReads[2] = reads[1], gReadAt = 0;
            for (unsigned i = 0; i < kChannels; ++i) ChannelFake(i)->Set(8, "p", tells[0] + i);
            for (unsigned i = 0; i < kChains; ++i) ChainFake(i)->Set(7, "p", tells[1] + i);
            ExtendChains();
            Fake &self = gFakes[kSelfFake];
            self.Set(10, "p", adds[0]), self.Set(18, "p", adds[1]);
            gItems.seed(itemSeed);
            gProbe[0] = gObj + 0x30, gProbe[1] = gObj + 0x38;
            gThrowAt = throwAt;
            Blob &b = out[side];
            const int how = Ended(b, [&] {
                gFailAt = failAt;
                FaceSlot<Fn>(3)(gObj + 0x50, nullptr, &reader);
            });
            gProbe[0] = gProbe[1] = nullptr;
            if (!side) how0 = how;
            DumpAll(b, mode);
            Events(b);
            EndSide(b);
        }
        paths.Hit(record ? 0 : 1);
        if (!reads[0]) paths.Hit(2);
        if (reads[0] > 2 && !huge) paths.Hit(3);
        if (!reads[1]) paths.Hit(4);
        if (reads[1] > 2 && !huge) paths.Hit(5);
        if (huge) paths.Hit(6);
        if (how0 == 1) paths.Hit(7);
        if (how0 == 2) paths.Hit(8);
        paths.Hit(9 + mode);
        if (nameText != 0xff) paths.Hit(12);
        if (!svcfx::Same(ctx, out[0], out[1], "target read", seed)) return;
    }
    paths.Check(ctx, "target read");
}

// ---- GetTypeInfo ----
DIFF_TEST(AnimTarget_GetTypeInfo, 0xa0e9f0)
{
    using Fn = void *(__fastcall *)(void *, void *, void *);
    Scope scope;
    static const char *const names[] = {"made", "alloc fails"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        const int failAt = seed % 3 == 0 ? 1 : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartTarget(side);
            std::mt19937 fill(seed * 7 + 14);
            LayTarget(gObj, fill, nullptr, "t");
            for (uint32_t i = 0; i < 0x10; i += 4) Put(gArea + i, Drawn(fill()));
            Blob &b = out[side];
            void *got = nullptr;
            const int how = Ended(b, [&] {
                gFailAt = failAt;
                got = FaceSlot<Fn>(4)(gObj + 0x50, nullptr, gArea);
            });
            b.push_back(Rec(P(got)));
            for (uint32_t i = 0; i < 0x10; i += 4) b.push_back(Rec(Word(gArea + i)));
            if (how == 0 && gBlockCount)
                for (uint32_t i = 0; i < 0x20; i += 4) b.push_back(Rec(Word(static_cast<uint8_t *>(gBlocks[0]) + i)));
            Events(b);
            EndSide(b);
        }
        paths.Hit(failAt);
        if (!svcfx::Same(ctx, out[0], out[1], "target type info", seed)) return;
    }
    paths.Check(ctx, "target type info");
}

// ---- Write ----
uint32_t WriteInfo(Fake *self, unsigned, const uint32_t *a)
{
    const uint8_t *const record = static_cast<const uint8_t *>(Ptr(a[0]));
    const uint32_t s = Word(record);
    Ev(Rec(s)), Ev(Word(record + 4)), Ev(Word(record + 8));
    if (s) LogString(Ptr(s)), Ev(Word(static_cast<const uint8_t *>(Ptr(s)) + 0x1c));
    return self->word[0];
}
// WriteString (the name): its text logged.
uint32_t WriteName(Fake *self, unsigned, const uint32_t *a)
{
    LogString(Ptr(a[0]));
    return self->word[1];
}

// Slot 5 is void (cIAnimTarget): the image leaves the last call's eax, which no caller reads (narrowed, lane 261210f).
DIFF_TEST(AnimTarget_Write, 0xa0eb50)
{
    using Fn = void(__fastcall *)(void *, void *, void *);
    Scope scope;
    ProbeScope probes;
    static const char *const names[] = {"no channels", "channels", "no chains", "chains", "throws in the record",
                                        "throws later", "alloc fails", "shrinks while written", "real", "decoy",
                                        "self fake", "count 2^31 or more"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        unsigned count[2], room[2];
        DrawShape(rng, count[0], room[0]);
        DrawShape(rng, count[1], room[1]);
        const unsigned mode = rng() % 3;
        const uint32_t selfCounts[2] = {rng() % 4 ? rng() % 6 : 0x80000000u + rng() % 4,
                                        rng() % 4 ? rng() % 6 : 0xffffffffu};
        const uint32_t throwAt = rng() % 4 == 0 ? (rng() % 3 == 0 ? 1 : 1 + rng() % (3 + count[0] + count[1])) : 0;
        const int failAt = rng() % 6 == 0 ? 1 + int(rng() % 2) : 0;
        const uint32_t mutRate = rng() % 3 == 0 ? 2 + rng() % 4 : 0, mutSeed = rng();
        const uint32_t r0 = rng(), r1 = rng(), r2 = rng(), r3 = rng();
        Blob out[2];
        int how0 = 0;
        bool mutated = false;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartTarget(side);
            std::mt19937 fill(seed * 7 + 4);
            DrawPick(fill);
            const void *const vbt = LayMode(mode, fill);
            LayTarget(gObj, fill, vbt, NameAt(fill()));
            LayItems(gObj + 0x34, fill, count[0], room[0], &ChannelFake);
            LayItems(gObj + 0x40, fill, count[1], room[1], &ChainFake);
            SetSelf(selfCounts[0], selfCounts[1]);
            Fake &writer = gFakes[0];
            writer.word[0] = r0, writer.word[1] = r1;
            writer.Set(28, "p", 0, &WriteInfo);
            writer.Set(24, "p", 0, &WriteName);
            writer.Set(10, "d", r2);
            writer.Set(27, "p", r3);
            gMut.seed(mutSeed), gMutRate = mutRate, gMutate = &Mutate;
            gProbe[0] = gObj + 0x38, gProbe[1] = gObj + 0x44;
            gThrowAt = throwAt;
            Blob &b = out[side];
            const int how = Ended(b, [&] {
                gFailAt = failAt;
                FaceSlot<Fn>(5)(gObj + 0x50, nullptr, &writer);
            });
            gProbe[0] = gProbe[1] = nullptr;
            gMutRate = 0;
            if (!side) {
                how0 = how;
                for (uint32_t w : svcfx::gEv) mutated |= w == evMutate;
            }
            DumpAll(b, mode);
            Events(b);
            EndSide(b);
        }
        if (mode != kSelf) {
            paths.Hit(count[0] ? 1 : 0);
            paths.Hit(count[1] ? 3 : 2);
        }
        if (throwAt == 1 && !failAt) paths.Hit(4);
        if (how0 == 1 && throwAt > 1) paths.Hit(5);
        if (how0 == 2) paths.Hit(6);
        if (mutated && mode == kReal) paths.Hit(7);
        paths.Hit(8 + mode);
        if (mode == kSelf && (selfCounts[0] >= 0x80000000u || selfCounts[1] >= 0x80000000u)) paths.Hit(11);
        if (!svcfx::Same(ctx, out[0], out[1], "target write", seed)) return;
    }
    paths.Check(ctx, "target write");
}

} // namespace
