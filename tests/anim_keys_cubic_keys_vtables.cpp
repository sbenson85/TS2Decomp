// The vtable route of nGZSceneDBAnim::cSharedChannelCubicKeys (lane 261122l: real C++ inheritance). Every slot of the
// object's three vtables (primary 4, the keys face 57, the cISharedChannel face 29), called through the tables the object
// carries: the image's (0xe630ec, 0xe63100, 0xe631e8 and the vbtable 0xe6325c, as the image's constructor stores them) on
// the original side, ours (the compiler's: tests/anim_keys_cubic_keys_tables.h) on our side, `this` the face the slot
// belongs to. Unlike the per-slot tests (each slot's adapter in a copy of the image's table, its callees logging fakes),
// the bodies' calls through the object's own tables reach the real bodies on each side: a slot-order mistake, a dropped
// override, a wrong thunk or a body calling the wrong slot shows here. Primary slot 0 is the compiler's scalar deleting
// destructor (flags 0: the object stays in the buffer; the image's constructor builds it again after the record). The
// target, its handler, the owner, the streams and the source are the fixture's fakes (tests/cubic_keys_fixture.h); every
// list has four keys or more, so the index arguments stay in range. The texts given to slots 9 and 10 fit the strings'
// own buffers (the fixture records the object's words raw; long texts, with their heap blocks, are the base tests').
#include "anim_keys_cubic_keys_tables.h"
#include "vt_pairs.h"
#include "cubic_keys_fixture.h"

using namespace ckfx;

namespace {

// A slot and its stack words, by kind:
//   c channel, i a key index, I an index with three keys after it, s a start (any word now and then), n a small count,
//   f a float, b a bool, w a word, m ShiftKeyTimes' mode, q an iid, 0 the flags 0,
//   o an out word (0x5e5e5e5e), x an in/out index (the start), t the target, r the reader, W the writer, S the source,
//   T a text, Z a string fake (the target of CopySwappedNameTo).
// What it answers: v nothing, d a word, b a bool (al), p a pointer, f a float (st0), R the type record, D destroys.
struct Case {
    uint8_t face, slot;
    const char *args;
    char ret;
};
// face 0 the primary (+0), 1 the cISharedChannel face (+0xa4), 2 the keys face (+0x9c)
constexpr const char *kChannelArgs[29] = {"qo", "",  "",   "r",   "",  "W", "", "tw", "w", "T",
                                          "T",  "w", "",   "",    "fffw", "",  "", "fwww", "fww", "",
                                          "Z",  "",  "",   "",    "",     "",  "", "",   ""};
// Slot 7's eax is not its answer (what the loop left; the per-slot test leaves it out too).
constexpr char kChannelRet[29] = {'b', 'd', 'd', 'v', 'R', 'v', 'd', 'v', 'v', 'd', 'p', 'v', 'b', 'v', 'd',
                                  'p', 'd', 'd', 'd', 'p', 'd', 'd', 'd', 'p', 'd', 'p', 'f', 'b', 'b'};
constexpr Case kKeys[] = {
    {2, 29, "nc", 'v'},     {2, 30, "ffffcb", 'v'}, {2, 31, "ffffcb", 'v'}, {2, 32, "ic", 'v'},    {2, 33, "c", 'v'},
    {2, 34, "", 'v'},       {2, 35, "fic", 'v'},    {2, 36, "fic", 'v'},    {2, 37, "fic", 'v'},   {2, 38, "fic", 'v'},
    {2, 39, "b", 'v'},      {2, 40, "", 'v'},       {2, 41, "bbS", 'v'},    {2, 42, "m", 'v'},     {2, 43, "Ic", 'v'},
    {2, 44, "c", 'd'},      {2, 45, "icooo", 'f'},  {2, 46, "ic", 'f'},     {2, 47, "ic", 'f'},    {2, 48, "ic", 'f'},
    {2, 49, "ic", 'f'},     {2, 50, "fsc", 'd'},    {2, 51, "ffscoo", 'b'}, {2, 52, "c", 'd'},     {2, 53, "", 'b'},
    {2, 54, "fffxcoo", 'p'}, {2, 55, "fxcoo", 'b'}, {2, 56, "fxco", 'b'},
    {0, 0, "0", 'D'},       {0, 1, "", 'p'},        {0, 2, "b", 'v'},       {0, 3, "Sc", 'v'},
};
constexpr unsigned kKeyCases = sizeof(kKeys) / sizeof(kKeys[0]);
constexpr unsigned kCount = kKeyCases + 2 * 29;

Case CaseAt(unsigned c)
{
    if (c < kKeyCases) return kKeys[c];
    c -= kKeyCases;
    const uint8_t face = c < 29 ? 1 : 2;
    const uint8_t slot = uint8_t(c % 29);
    return {face, slot, kChannelArgs[slot], kChannelRet[slot]};
}

template <class R, size_t... I> R CallWords(void *fn, void *self, const uint32_t *a, std::index_sequence<I...>)
{
    using Fn = R(__fastcall *)(void *, void *, decltype((void)I, uint32_t())...);
    return reinterpret_cast<Fn>(fn)(self, nullptr, a[I]...);
}
// Slot `slot` of `self`'s own vtable with `n` stack words (thiscall through __fastcall).
template <class R> R CallSlotN(void *self, unsigned slot, unsigned n, const uint32_t *a)
{
    void *const fn = (*static_cast<void *const *const *>(self))[slot];
    switch (n) {
    case 0: return CallWords<R>(fn, self, a, std::make_index_sequence<0>());
    case 1: return CallWords<R>(fn, self, a, std::make_index_sequence<1>());
    case 2: return CallWords<R>(fn, self, a, std::make_index_sequence<2>());
    case 3: return CallWords<R>(fn, self, a, std::make_index_sequence<3>());
    case 4: return CallWords<R>(fn, self, a, std::make_index_sequence<4>());
    case 5: return CallWords<R>(fn, self, a, std::make_index_sequence<5>());
    case 6: return CallWords<R>(fn, self, a, std::make_index_sequence<6>());
    default: return CallWords<R>(fn, self, a, std::make_index_sequence<7>());
    }
}

constexpr uint32_t kOutTag = 0x00400000;

// The object's words after the destructor: all but the strings (their buffers are freed) and the list of lists (null or
// not); our side's table words as the image's.
void AfterDestroy(const uint8_t *obj, bool ours, Blob &b)
{
    const auto *w = reinterpret_cast<const uint32_t *>(obj);
    for (uint32_t off = 0; off < 0xa8; off += 4) {
        if ((off >= 0x0c && off < 0x4c) || (off >= 0x60 && off < 0x80)) continue;
        const uint32_t v = w[off / 4];
        if (off >= 0x8c && off < 0x98) b.push_back(v != 0);
        else b.push_back(ours ? cubic_keys_tables::VtWord(v) : v);
    }
}

} // namespace

DIFF_TEST(AnimKeys_CubicKeys_Slots, 0x9e31a0)
{
    Init(ctx);
    NewPatch patch;
    std::mt19937 rng(0xc0e31a0);
    static const uint32_t kIids[] = {0x7d35d70a, 1, 0x5b0aaa74, 0xbb11a53e, 0xfb01a840, 0x7d35d70b, 0, 0x5d35d710};
    static const char *const kTexts[] = {"", "ArmL", "spine_twist_up", "l_hand_a"};
    const void *const tables[2][4] = {
        {ctx.image.At(Object::kVTable), ctx.image.At(Object::kKeysVTable), ctx.image.At(Object::kFaceVTable),
         ctx.image.At(Object::kVbTable)},
        {&cubic_keys_tables::VTF_CubicVt, &cubic_keys_tables::VTF_CubicKeysVt, &cubic_keys_tables::VTF_CubicFaceVt,
         &cubic_keys_tables::VTF_CubicVb}};
    unsigned hits[kCount] = {};
    for (int t = 0; t < 40 * int(kCount); ++t) {
        const unsigned c = unsigned(t) % kCount;
        const Case k = CaseAt(c);
        // the shape: one to three lists of four keys or more, a target answering their count
        Shape sh;
        sh.seed = rng();
        const uint32_t lists = 1 + rng() % 3;
        for (uint32_t l = 0; l < lists; ++l) sh.lists.push_back(SortedList(rng, 4, 7));
        sh.outerCap = lists + rng() % 3;
        sh.maxTime = rng() % 4 ? LatestOf(sh) : RandomValue(rng);
        sh.flag88 = uint8_t(rng() % 3 == 0 ? rng() : rng() % 2);
        sh.flag89 = uint8_t(rng() % 3 == 0 ? rng() : rng() % 2);
        sh.target = P(&F(kTarget));
        gK = Knobs{};
        gK.components = int32_t(lists);
        gK.count = 3;
        gS4.Clear(), gS10.Clear(), gS11.Clear();
        for (int i = 0; i < 4; ++i) gS10.Add(rng() % 3 == 0 ? rng() % 2 : rng()); // cSharedChannel's words
        for (uint32_t l = 0; l < lists; ++l) {
            const uint32_t n = rng() % 3;
            gS10.Add(n);
            for (uint32_t j = 0; j < 4 * n; ++j) gS11.Add(double(int(rng() % 4001) - 2000) / 16.0);
        }
        gS4.Add(rng() % 2), gS4.Add(rng() % 2);
        const bool handler = k.slot != 14 || k.face == 0 || rng() % 2; // only slot 14 checks for none (as the image)
        const uint32_t ownerInfo = rng();
        std::vector<CubicKey> src = SortedList(rng, 1, 6).keys;
        // the arguments, the same on both sides
        const uint32_t ch = rng() % lists;
        const uint32_t size = uint32_t(sh.lists[ch].keys.size());
        const uint32_t start = rng() % 6 == 0 ? rng() : rng() % size;
        uint32_t a[8] = {};
        unsigned n = 0, outs = 0;
        uint32_t outInit[4] = {};
        for (const char *p = k.args; *p; ++p, ++n) {
            uint32_t &w = a[n];
            switch (*p) {
            case 'c': w = ch; break;
            case 'i': w = rng() % size; break;
            case 'I': w = rng() % (size - 3); break;
            case 's': w = start; break;
            case 'n': w = rng() % 9; break;
            case 'f': w = FloatBits(rng() % 3 ? float(int(rng() % 160) - 40) / 4.0f : RandomValue(rng)); break;
            case 'b': w = rng() % 2; break;
            case 'w': w = rng() % 3 == 0 ? rng() % 2 : rng(); break;
            case 'm': w = rng() % 3 == 0 ? 33 : rng() % 2 ? 34 : rng(); break;
            case 'q': w = rng() % 4 == 0 ? rng() : kIids[rng() % 8]; break;
            case '0': w = 0; break;
            case 'o': outInit[outs++] = 0x5e5e5e5e, w = 0; break;
            case 'x': outInit[outs++] = start, w = 0; break;
            case 't': w = P(&F(kTarget)); break;
            case 'r': w = P(&gIn); break;
            case 'W': w = P(&gOut); break;
            case 'S': w = P(&gSrc); break;
            case 'T': w = P(kTexts[rng() % 4]); break;
            case 'Z': w = P(&F(kName)); break;
            default: std::abort(); // a test bug
            }
        }
        const bool destroys = k.ret == 'D';
        static uint32_t outBuf[2][4];
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = RunSide(
                s, sh, -1,
                [&] {
                    HandlerFakes(handler);
                    F(kHeld).Set(6, "", 0u, &RetV0);
                    F(kHeld).value[0] = ownerInfo;
                    F(kName).Set(16, "p", 0x1616u);
                    PrepareSource(src);
                },
                [&](Side &sd, int side) {
                    uint8_t *o = sd.obj;
                    *reinterpret_cast<const void **>(o) = tables[side][0];
                    *reinterpret_cast<const void **>(o + 0x9c) = tables[side][1];
                    *reinterpret_cast<const void **>(o + 0xa4) = tables[side][2];
                    *reinterpret_cast<const void **>(o + 4) = tables[side][3];
                    const uint32_t refs = 3, owner = P(&F(kHeld));
                    std::memcpy(o + 8, &refs, 4);
                    std::memcpy(o + 0x58, &owner, 4);
                    std::memcpy(outBuf[side], outInit, sizeof(outInit));
                    AddRange(outBuf[side], sizeof(outInit), kOutTag); // (before the counters: the list may grow)
                },
                [&](Side &sd, Blob &out) {
                    uint8_t *o = sd.obj;
                    uint32_t words[8];
                    std::memcpy(words, a, sizeof(words));
                    uint32_t *const outWords = outBuf[s];
                    unsigned at = 0;
                    for (unsigned i = 0; k.args[i]; ++i)
                        if (k.args[i] == 'o' || k.args[i] == 'x') words[i] = P(&outWords[at++]);
                    if (k.ret == 'R') // the type record {name, id, count}
                        words[0] = P(outWords), outWords[0] = 0x11111111, outWords[1] = 0x22222222,
                        outWords[2] = 0x33333333;
                    void *self = k.face == 0 ? static_cast<void *>(o) : static_cast<void *>(o + (k.face == 1 ? 0xa4 : 0x9c));
                    switch (k.ret) {
                    case 'f': out.push_back(FloatBits(CallSlotN<float>(self, k.slot, n, words))); break;
                    case 'b': out.push_back(CallSlotN<uint32_t>(self, k.slot, n, words) & 0xff); break;
                    case 'd': out.push_back(CallSlotN<uint32_t>(self, k.slot, n, words)); break;
                    case 'p': out.push_back(Norm(CallSlotN<uint32_t>(self, k.slot, n, words))); break;
                    case 'R': {
                        out.push_back(Norm(CallSlotN<uint32_t>(self, k.slot, 1, words)));
                        const auto *str = reinterpret_cast<const uint8_t *>(uintptr_t(outWords[0]));
                        out.push_back(outWords[1]);
                        out.push_back(outWords[2]);
                        out.push_back(vtpair::IsTable(vtpair::WordAt(str), 0xd9b470));
                        out.push_back(Hash(reinterpret_cast<const std::string *>(str + 4)->c_str()));
                        uint32_t refs;
                        std::memcpy(&refs, str + 0x1c, 4);
                        out.push_back(refs);
                        // released through its own vtable (refs 1 to 0 frees both blocks)
                        gArmed = false;
                        reinterpret_cast<uint32_t(__thiscall *)(const void *)>(
                            (*reinterpret_cast<void *const *const *>(str))[2])(str);
                        outWords[0] = 0;
                        break;
                    }
                    case 'D':
                        CallSlotN<uint32_t>(self, k.slot, n, words);
                        AfterDestroy(o, s == 1, out);
                        gCtor(o, 1); // built again (the image's tables) for the fixture's record and destructor
                        break;
                    default: CallSlotN<uint32_t>(self, k.slot, n, words); break;
                    }
                    for (unsigned i = 0; i < at; ++i)
                        out.push_back(k.slot == 0 && k.face != 0 ? NormOut(outWords[i]) : outWords[i]);
                    SourceKeys(out);
                    if (s == 1 && !destroys) cubic_keys_tables::MapTables(o);
                });
        ++ctx.cases;
        ++hits[c];
        char what[48];
        std::snprintf(what, sizeof(what), "Slots: face %u slot %u", k.face, k.slot);
        Same(ctx, r[0], r[1], what, uint32_t(t));
    }
    for (unsigned c = 0; c < kCount; ++c)
        if (hits[c] < 40) ctx.Fail("Slots: face %u slot %u ran %u times", CaseAt(c).face, CaseAt(c).slot, hits[c]);
}
