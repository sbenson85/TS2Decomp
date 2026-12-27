// The slots test of nGZSceneDBAnim::cAnimResourceConst through the object's own vtables (lane 261122m, the class as real
// C++ inheritance): each side constructs its object with its own constructor (the image's 0xa10b10, ours through the
// /alternatename alias), so the original side's tables are the image's and ours our compiler's. The image is loaded
// through the virtual base's own slot 3 (the image's ReadImage on one side, ours on the other), then one slot is called
// through the primary (+0), the virtual base (+0x58) or the face (+0x2c) table. Fixture: tests/anim_res_fixture.h.
// Covered: primary 0 QueryInterface, 1 AddRef; the virtual base's 0 QueryInterface, 3 Read, 4 GetTypeInfo, 18 / 19
// the records (their texts: the image answers its own .rdata, we our literals); the face's own getters and setters
// (16-17, 20-25, 29-34, 36-61, 63-64; 29 SetHeld is the image's 0x9dc390, folded with cChannelTypeF's SetStrategy).
// Left out: the cGZPersistResource key slots and cSGResource's virtual-base slots (cSGResource's bodies, tested with it
// in tests/sg_resource_class.cpp), the face's no-op setters, 35 GetProperty, 62 BuildFromSource and 65 SectionSizes
// (their own tests, anim_res_build.cpp and anim_res_stats.cpp, call them through the face's table).
#include "anim_res_fixture.h"

namespace {

using namespace arfx;
using Obj = cAnimResourceConst;
using CtorFn = void *(__fastcall *)(void *, void *, uint32_t);

struct ConstSlot {
    uint8_t face; // 0 primary, 1 the virtual base, 2 the face
    uint8_t slot;
};
constexpr ConstSlot kConstSlots[] = {
    {0, 0},  {0, 1},  {1, 0},  {1, 3},  {1, 4},  {1, 18}, {1, 19}, {2, 16}, {2, 17}, {2, 20}, {2, 21}, {2, 22},
    {2, 23}, {2, 24}, {2, 25}, {2, 29}, {2, 30}, {2, 31}, {2, 32}, {2, 33}, {2, 34}, {2, 36}, {2, 37}, {2, 38}, {2, 39},
    {2, 40}, {2, 41}, {2, 42}, {2, 43}, {2, 44}, {2, 45}, {2, 46}, {2, 47}, {2, 48}, {2, 49}, {2, 50}, {2, 51},
    {2, 52}, {2, 53}, {2, 54}, {2, 55}, {2, 56}, {2, 57}, {2, 58}, {2, 59}, {2, 60}, {2, 61}, {2, 63}, {2, 64}};
constexpr uint32_t kConstFaceAt[3] = {0, Obj::kSecondaryOffset, Obj::kFaceOffset};

template <class R, class... A> R CallAt(void *self, unsigned slot, A... a)
{
    return reinterpret_cast<R(__fastcall *)(void *, void *, A...)>(vtfaces::SlotOf(self, slot))(self, nullptr, a...);
}

uint32_t FloatWord(float f)
{
    uint32_t bits;
    std::memcpy(&bits, &f, 4);
    return bits;
}

} // namespace

DIFF_TEST(AnimResourceConst_Slots, 0xa165b0)
{
    const CtorFn ctors[2] = {ctx.Original<CtorFn>(kCtor), reinterpret_cast<CtorFn>(OurResCtor())};
    arfx::Scope scope;
    // every chain slot the read leaves is 0 or a counted object (a declined answer would leave the image's bytes there,
    // which Unload and the destructor release as an object)
    struct LifeDirector {
        LifeDirector() { gLifeDirector = true; }
        ~LifeDirector() { gLifeDirector = false; }
    } lifeDirector;
    static const char *const names[] = {"primary", "virtual base", "face", "no image", "targets"};
    Paths<std::size(names)> paths{names};
    static const uint32_t kIids[] = {cAnimResourceConst::kIid, cAnimResourceConst::kResourceIid,
                                     cAnimResourceConst::kSerializableIid, 0x9b4bbca3, 0x456b8f1d, 1};
    for (uint32_t seed = 0; seed < 2400; ++seed) {
        std::mt19937 rng(seed + 52000);
        const ConstSlot c = kConstSlots[seed % std::size(kConstSlots)];
        Shape shape;
        shape.vb = 3 + rng() % 6;
        std::vector<uint8_t> source = Build(rng, shape);
        // ImageSize sizes the image by its header's version byte: one the builder drew past the layout makes it walk a
        // layout the image doesn't have (anim_res_stats.cpp's ImageSize test lays its images by version), so here the
        // byte is left for the read to fill from the type version
        if (c.face == 2 && c.slot == 64 && source.size() > 7) source[7] = 0;
        const bool load = rng() % 8 != 0;
        Walk walk;
        if (load && (!WalkImage(BlockBytes(source, uint32_t(source.size())), shape.vb, walk) || !walk.ok)) continue;
        const uint32_t slack = load ? uint32_t((std::max)(int64_t(0), int64_t(walk.reach) - int64_t(source.size()))) : 0;
        const uint32_t iid = kIids[rng() % std::size(kIids)];
        const uint32_t a0 = rng() % 3 ? rng() % 10 : rng(), a1 = rng() % 3 ? rng() % 10 - 1 : rng();
        const uint32_t pick = rng();
        const unsigned layout = rng(), answers = rng();
        Blob out[2];
        uint32_t count = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            Start(), SetServices();
            std::mt19937 fill(layout);
            for (uint32_t off = 0; off < Obj::kSize; off += 4) Put(gObj + off, Drawn(fill()));
            Blob &b = out[side];
            ctors[side](gObj, nullptr, 1);
            for (uint32_t off = 0xc; off < 0x1c; off += 4) Put(gObj + off, Drawn(fill()));
            Put(gObj + 4, fill() % 8);
            // the flags and the word +0x3c as some earlier SetFlagBits / SetPreviousLink left them (the constructor clears
            // both; a cleared word leaves the flag getters 0 whichever bit they read)
            Put(gObj + 0x34, fill()), Put(gObj + 0x3c, fill());
            std::mt19937 director(answers);
            for (uint32_t &a : gDirectorAnswers) a = director() % 2 ? kDecline : P(gCounted[director() % 4]);
            gSource = source, gSize = uint32_t(source.size()), gVersion = shape.vb, gTypeWord4 = Drawn(fill());
            gTypeNames = 0, gName = "anim", gSegmentAnswer = 0, gSlack = slack;
            uint8_t *const vbase = gObj + Obj::kSecondaryOffset;
            const bool readSlot = c.face == 1 && c.slot == 3;
            if (load && !readSlot) Ended(b, [&] { CallAt<void>(vbase, 3, static_cast<void *>(&svcfx::gObjs[1])); });
            const uint8_t *const block = static_cast<const uint8_t *>(Ptr(Word(gObj + 0x50)));
            const size_t blockLength = source.size() + slack;
            const uint8_t *const header = static_cast<const uint8_t *>(Ptr(Word(gObj + 0x44)));
            if (!side) count = header ? Load<uint16_t>(header + 2) : 0;
            const uint8_t *const records = static_cast<const uint8_t *>(Ptr(Word(gObj + 0x48)));
            const auto rec = [&](const void *p) { return BlockRec(P(p), block, blockLength); };
            uint8_t *const self = gObj + kConstFaceAt[c.face];
            // the calls that read the records only with an image that has some (an empty image's pointer is null)
            const bool targets = header && records && count;
            Ended(b, [&] {
                switch (c.face * 100 + c.slot) {
                case 0: case 100: // QueryInterface
                    Put(gArea + 0x100, 0x5e771e00u);
                    b.push_back(CallAt<uint32_t>(self, 0, iid, reinterpret_cast<void **>(gArea + 0x100)) & 0xff);
                    b.push_back(Rec(ResVtWord(Word(gArea + 0x100))));
                    break;
                case 1: b.push_back(CallAt<uint32_t>(self, 1)); break;
                case 103:
                    CallAt<void>(self, 3, static_cast<void *>(&svcfx::gObjs[1]));
                    break;
                case 104: {
                    auto *const info = static_cast<cPersistTypeInfo *>(CallAt<void *>(self, 4, gArea + 0x100));
                    b.push_back(Rec(P(info))), b.push_back(info->mTypeId), b.push_back(info->mVersion);
                    b.push_back(Rec(P(info->mName)));
                    break;
                }
                case 118: case 119: LogText(CallAt<const char *>(self, c.slot)); break;
                case 216: case 217: case 233: case 234:
                    if (header) b.push_back(rec(CallAt<void *>(self, c.slot)));
                    break;
                case 220: case 221:
                    if (targets) b.push_back(rec(CallAt<void *>(self, c.slot, a0 % (count + 1))));
                    break;
                case 222: case 223:
                    if (targets) b.push_back(rec(CallAt<void *>(self, c.slot, a0, int32_t(a1 % (count + 1)))));
                    break;
                case 224: case 225:
                    if (targets) b.push_back(rec(CallAt<void *>(self, c.slot, int32_t(a1 % (count + 1)))));
                    break;
                case 229: { // the held object (+0x38) none or a counted one; the new one none, the same or another
                    void *const objects[4] = {nullptr, gCounted[0], gCounted[1], gCounted[2]};
                    void *const held = objects[pick % 4], *const given = (pick >> 2) % 3 ? objects[a0 % 4] : held;
                    PutP(gObj + 0x38, held);
                    if (held) ++gFakes[kFirstCountedFake + unsigned(static_cast<uint32_t *>(held) - gCounted[0]) / 16].refs;
                    CallAt<void>(self, 29, given);
                    break;
                }
                case 230: CallAt<void>(self, 30, pick); break;
                case 231: CallAt<void>(self, 31, a0 & 0x101, pick); break;
                case 232: {
                    uint32_t *const words = reinterpret_cast<uint32_t *>(gArea + 0x100);
                    words[0] = words[1] = 0xa5a5a5a5u;
                    b.push_back(Rec(P(CallAt<uint32_t *>(self, 32, words)))), b.push_back(words[0]), b.push_back(words[1]);
                    break;
                }
                case 236: case 237: case 239: case 240: case 241: case 242: case 244: case 245: case 246: case 247:
                    if (header) b.push_back(FloatWord(CallAt<float>(self, c.slot)));
                    break;
                case 243:
                    if (header) b.push_back(FloatWord(CallAt<float>(self, 43, a0 & 0x101)));
                    break;
                case 238: case 248: case 251: case 252: case 253: case 254:
                    if (header) b.push_back(CallAt<uint32_t>(self, c.slot) & (c.slot >= 53 ? 0xffu : ~0u));
                    break;
                case 249: {
                    // a record (or one past them), the header (no record), or a word no record is at
                    const void *const target = !targets  ? static_cast<const void *>(gArea)
                                               : pick % 3 ? static_cast<const void *>(records + 0x1c * (a0 % (count + 1)))
                                               : pick % 2 ? static_cast<const void *>(header)
                                                          : static_cast<const void *>(records + 4);
                    if (header) b.push_back(CallAt<uint32_t>(self, 49, target));
                    break;
                }
                case 250:
                    if (header) b.push_back(CallAt<uint32_t>(self, 50, a0));
                    break;
                case 255:
                    if (header) b.push_back(CallAt<uint32_t>(self, 55, pick % 4 ? a0 : pick) & 0xff);
                    break;
                case 256: case 261: b.push_back(CallAt<uint32_t>(self, c.slot)); break;
                case 257: case 258: case 259: b.push_back(CallAt<uint32_t>(self, c.slot) & 0xff); break;
                case 260: b.push_back(Rec(P(CallAt<void *>(self, 60)))); break;
                case 263: CallAt<void>(self, 63); break;
                case 264: b.push_back(CallAt<uint32_t>(self, 64)); break;
                default: ctx.Fail("slot %u.%u has no case", c.face, c.slot);
                }
            });
            DumpObject(b, gObj, false, block, blockLength);
            DumpCounts(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(c.face);
        if (!load) paths.Hit(3);
        if (count) paths.Hit(4);
        if (!svcfx::Same(ctx, out[0], out[1], "const slots", seed)) return;
    }
    paths.Check(ctx, "const slots");
}
