// The slots test of nGZSceneDBAnim::cAnimResource through the object's own vtables (lane 261122q, the class as real C++
// inheritance): each side builds its object with its own constructor (the image's 0xa0ee00, ours through the
// /alternatename alias), so the original side's tables are the image's and ours our compiler's; the state is then laid
// as tests/anim_res_edit_fx.h's Lay does, and one slot is called through the primary (+0), the virtual base (+0xc4) or
// the face (+0xcc) table. A dumped word that is one of our tables is recorded as the image's of the same face.
// Covered: primary 0 QueryInterface, 1 AddRef; the virtual base's 0 QueryInterface, 1 AddRef, 2 Release (the count kept
// off 1: the delete is the destructor tests'), 4 GetTypeInfo, 18 / 19 the records (their texts: the image answers its
// own .rdata, we our literals) and cSGResource's slots the class reaches through vtordisp thunks (6, 7, 9, 16, 22, 23,
// 24); every face slot (all the class's own code since lane 261124q; 35 GetProperty here through its thunk 0xa0f4c6,
// its paths in AnimResource_EventProperty). Read and Write (the virtual base's 3 and 5):
// AnimResource_ReadThenWriteOwnTables (anim_res_edit_stream.cpp).
//   The targets (gT) answer slot 28 (Kind) from a drawn kind (7 the face kind one in four), slot 29 (IsValidKind) from
// drawn answers in turn, slot 34 (AnyChainMatches, through an extended table: the fakes have 32 slots, so it lands on
// their slot 30) from a drawn answer per target, and slots 31 / 13 / 11 (ChannelsCount, ChannelsAt, RemoveChannel) from
// a drawn channel list per target that a removal erases from (as PruneChannels, 0xa0fc10, uses them: the count, the
// channel at j, the removal of j). A channel (gChannels) answers cISharedChannel's slot 16 (its type: the body and face
// ids 0xa0fc10 compares, near misses, others) and 19 (its name: the detail names, case flips, near misses, others).
#include "anim_res_edit_fx.h"

#include <cctype>
#include <string>
#include <vector>

namespace {

using namespace erfx;

struct OwnSlot {
    uint8_t face; // 0 primary, 1 the virtual base, 2 the face
    uint8_t slot;
};
constexpr OwnSlot kOwnSlots[] = {
    {0, 0},  {0, 1},  {1, 0},  {1, 1},  {1, 4},  {1, 6},  {1, 7},  {1, 9},  {1, 16}, {1, 18}, {1, 19}, {1, 22},
    {1, 23}, {1, 24}, {2, 0},  {2, 29}, {2, 1},  {2, 2},  {2, 3},  {2, 4},  {2, 5},  {2, 6},  {2, 7},  {2, 8},  {2, 9},  {2, 10},
    {2, 11}, {2, 12}, {2, 13}, {2, 14}, {2, 15}, {2, 16}, {2, 17}, {2, 18}, {2, 19}, {2, 20}, {2, 21}, {2, 22},
    {2, 23}, {2, 24}, {2, 25}, {2, 26}, {2, 27}, {2, 28}, {2, 30}, {2, 31}, {2, 32}, {2, 33}, {2, 34}, {2, 36},
    {2, 37}, {2, 38}, {2, 39}, {2, 40}, {2, 41}, {2, 42}, {2, 43}, {2, 44}, {2, 45}, {2, 46}, {2, 47}, {2, 48},
    {2, 49}, {2, 50}, {2, 51}, {2, 52}, {2, 53}, {2, 54}, {2, 55}, {2, 56}, {2, 57}, {2, 58}, {2, 59}, {2, 60},
    {2, 61}, {2, 35}, {1, 2}};
constexpr uint32_t kOwnFaceAt[3] = {0, kSec, kFace};

template <class R, class... A> R CallAt(void *self, unsigned slot, A... a)
{
    return reinterpret_cast<R(__fastcall *)(void *, void *, A...)>(vtfaces::SlotOf(self, slot))(self, nullptr, a...);
}

// ---- the targets' channels (read from PruneChannels, 0xa0fc10: the count, the channel at j, its type and name, the
// removal of j) ----
constexpr const char *kBodyNames[] = {
    "r_longsleeve", "r_shortsleeve", "l_longsleeve", "l_shortsleeve", "r_pantsleg", "r_shorts", "l_pantsleg",
    "l_shorts",     "dress",         "ponytail",     "breathe_trans", "r_thumb0",   "r_thumb1", "r_thumb2",
    "r_index0",     "r_index1",      "r_pinky0",     "r_pinky1",      "l_thumb0",   "l_thumb1", "l_thumb2",
    "l_index0",     "l_index1",      "l_pinky0",     "l_pinky1",      "r_toe",      "l_toe",
};
constexpr const char *kFaceNames[] = {
    "r_eye",     "l_eye",     "r_brow",    "l_brow",    "r_scrunch", "l_scrunch", "pinch",   "r_zcorner", "l_zcorner",
    "r_ycorner", "l_ycorner", "r_xcorner", "l_xcorner", "zt_mouth",  "zb_mouth",  "y_mouth", "x_mouth",   "r_growl",
    "l_growl",   "x_nose",    "z_nose",    "y_nose",    "r_cheekpuff", "l_cheekpuff", "t_topgrow",
};
constexpr uint32_t kChannelIds[] = {0xfb5b3383, 0x9b5b3506, 0x69c7eb40}; // two body types, the face type

struct Channel {
    void **vt;
    uint32_t index;
    uint32_t type;
    const char *name;
};
constexpr unsigned kChannelsPer = 5, kChannels = kTargets * kChannelsPer;
Channel gChannels[kChannels];
void *gChannelVt[20];
char gChannelNames[kChannels][320];
void *gTargetExtVt[kTargets][36]; // the targets' tables with slot 34 (their slot 30's stand-in)
std::vector<uint32_t> gLists[kTargets]; // each target's channels (indexes into gChannels), in room made before arming
uint32_t gChain[kTargets];              // each target's slot 34 answer
uint32_t gKinds[kTargets];              // each target's slot 28 answer
unsigned gRemoved[2];                   // the channels removed: of a body type (or other), of the face type

uint32_t __fastcall ChannelType(Channel *c, void *) { return Ev(0x816), Ev(c->index), c->type; }
const char *__fastcall ChannelName(Channel *c, void *) { return Ev(0x819), Ev(c->index), c->name; }
unsigned TargetOf(const Fake *f) { return unsigned(f - gT); }
uint32_t ChannelsCount(Fake *f, unsigned, const uint32_t *) { return uint32_t(gLists[TargetOf(f)].size()); }
uint32_t ChannelsAt(Fake *f, unsigned, const uint32_t *a)
{
    const std::vector<uint32_t> &list = gLists[TargetOf(f)];
    return a[0] < list.size() ? P(&gChannels[list[a[0]]]) : P(gArea); // gArea: a walk past the list
}
uint32_t RemoveChannel(Fake *f, unsigned, const uint32_t *a)
{
    std::vector<uint32_t> &list = gLists[TargetOf(f)];
    if (a[0] < list.size()) {
        ++gRemoved[gChannels[list[a[0]]].type == kChannelIds[2] ? 1 : 0];
        list.erase(list.begin() + a[0]);
    }
    return 0;
}
// The out string's Copy (slot 17): the text of the string it is given (its address is a local's of the body).
uint32_t PropertyOut(Fake *, unsigned, const uint32_t *a) { return LogString(Ptr(a[0])), 0; }
bool IsDetailName(const char *name)
{
    for (const char *n : kBodyNames)
        if (_stricmp(name, n) == 0) return true;
    for (const char *n : kFaceNames)
        if (_stricmp(name, n) == 0) return true;
    return false;
}
uint32_t ChainAnswer(Fake *f, unsigned, const uint32_t *) { return gChain[TargetOf(f)]; }

// A channel's name: a detail name of either list (as it is or with its case flipped), a near miss, or another.
std::string DrawChannelName(std::mt19937 &rng, bool face) // from its type's list (`face`) two in three
{
    const bool fromFace = rng() % 3 ? face : rng() % 2;
    std::string s = fromFace ? kFaceNames[rng() % std::size(kFaceNames)] : kBodyNames[rng() % std::size(kBodyNames)];
    switch (rng() % 9) {
    case 0:
    case 1:
        for (char &c : s)
            if (rng() % 2) c = char(std::toupper(uint8_t(c)));
        break;
    case 2: s.pop_back(); break;
    case 3: s += 'x'; break;
    case 4: s[rng() % s.size()] ^= 0x20; break; // '_' <-> DEL, digits <-> controls, letters' case
    case 5: s = rng() % 2 ? "" : std::string(300, 'a'); break;
    default: break;
    }
    return s;
}
uint32_t DrawChannelType(std::mt19937 &rng)
{
    switch (rng() % 6) {
    case 0: return kChannelIds[rng() % 3] ^ 1u << (rng() % 32);
    case 1: return rng();
    default: return kChannelIds[rng() % 3];
    }
}

struct Channels {
    uint32_t types[kChannels];
    std::string names[kChannels];
    unsigned counts[kTargets];
};
Channels DrawChannels(std::mt19937 &rng)
{
    Channels c;
    for (unsigned i = 0; i < kChannels; ++i)
        c.types[i] = DrawChannelType(rng), c.names[i] = DrawChannelName(rng, c.types[i] == kChannelIds[2]);
    for (unsigned t = 0; t < kTargets; ++t) c.counts[t] = rng() % 4 ? rng() % (kChannelsPer + 1) : 0;
    return c;
}
void LayChannels(const Channels &c)
{
    svcfx::AddRange(gChannels, sizeof(gChannels), 0x3a000000);
    svcfx::AddRange(gChannelVt, sizeof(gChannelVt), 0x3b000000);
    svcfx::AddRange(gChannelNames, sizeof(gChannelNames), 0x3c000000);
    svcfx::AddRange(gTargetExtVt, sizeof(gTargetExtVt), 0x3d000000);
    gRemoved[0] = gRemoved[1] = 0;
    for (void *&s : gChannelVt) s = nullptr;
    gChannelVt[16] = reinterpret_cast<void *>(&ChannelType);
    gChannelVt[19] = reinterpret_cast<void *>(&ChannelName);
    for (unsigned i = 0; i < kChannels; ++i) {
        std::memcpy(gChannelNames[i], c.names[i].c_str(), c.names[i].size() + 1);
        gChannels[i] = {gChannelVt, i, c.types[i], gChannelNames[i]};
    }
    for (unsigned t = 0; t < kTargets; ++t) {
        gLists[t].clear();
        for (unsigned j = 0; j < c.counts[t]; ++j) gLists[t].push_back(t * kChannelsPer + j);
        Fake &f = gT[t];
        f.Set(28, "", gKinds[t]);
        f.Set(31, "", 0, &ChannelsCount);
        f.Set(13, "d", 0, &ChannelsAt);
        f.Set(11, "d", 0, &RemoveChannel);
        f.Set(30, "d", 0, &ChainAnswer);
        for (unsigned s = 0; s < 36; ++s) gTargetExtVt[t][s] = s < kFakeSlots ? f.table[s] : nullptr;
        gTargetExtVt[t][34] = f.table[30];
        f.vt = gTargetExtVt[t];
    }
}

uint32_t FloatWord(float f)
{
    uint32_t bits;
    std::memcpy(&bits, &f, 4);
    return bits;
}

} // namespace

DIFF_TEST(AnimResource_Slots, 0xa0ee00)
{
    const CtorFn ctors[2] = {ctx.Original<CtorFn>(kEdCtor), reinterpret_cast<CtorFn>(OurEdCtor())};
    arfx::Scope scope;
    static const char *const names[] = {"primary", "virtual base", "face", "targets", "no vector", "body channel pruned",
                                        "face channel pruned", "prune kept a detail-named channel", "prune flag clear",
                                        "a chain matches"};
    Paths<std::size(names)> paths{names};
    static const uint32_t kIids[] = {0x5b0aaa74, 0x7b007916, 0x7b007917, 0x9b4bbca3, 0xbb11a53e, 0x9b11bf70,
                                     1,          0x456b8f1d, 0,          0xfb426c63};
    // 2400 seeds over the slots, then 1600 more on PruneChannels and AnyTargetChainMatches alone (their walks), then 600
    // on Phase alone (its octants)
    for (uint32_t seed = 0; seed < 4600; ++seed) {
        std::mt19937 rng(seed + 61000);
        const OwnSlot c = seed < 2400   ? kOwnSlots[seed % std::size(kOwnSlots)]
                          : seed < 4000 ? OwnSlot{2, uint8_t(seed % 2 ? 55 : 28)}
                                        : OwnSlot{2, 43};
        State s = DrawState(rng);
        const uint32_t iid = kIids[rng() % std::size(kIids)];
        const uint32_t a0 = rng() % 3 ? rng() % 10 : rng(), a1 = rng() % 3 ? rng() % 10 : rng();
        const uint32_t pick = rng();
        // case 249: an empty vector with room one time in three (TargetIndex returns -1 before its walk)
        if (c.face == 2 && c.slot == 49 && pick % 3 == 0) s.vector = true, s.targets = 0, s.room = 1 + pick % 3;
        const float f = rng() % 4 ? float(int32_t(rng() % 2000) - 1000) / 8.0f : std::bit_cast<float>(blfx::EdgeBits(rng));
        const std::string text = DrawText(rng), value = DrawText(rng);
        const unsigned layout = rng();
        const Channels channels = DrawChannels(rng);
        uint32_t kinds[kTargets], chain[kTargets], valid[64];
        for (uint32_t &k : kinds) k = rng() % 3 ? (rng() % 3) : 7; // slots 22, 23 and 50 ask 0-3 (a1 % 4, a1)
        for (uint32_t &v : chain) v = rng() % 3 ? rng() % 2 : rng() & ~0xffu | (rng() % 2);
        for (uint32_t &v : valid) v = rng() % 3 ? rng() % 2 : rng();
        const bool pruneFlag = rng() % 5 != 0; // case 228: +0xbc set (else cleared)
        // case 232: the resource key's words (+0x0c, cGZPersistResource's, which the constructor zeroes), drawn apart
        uint32_t key[4];
        for (uint32_t &k : key) k = rng();
        // case 243: Phase's octant k = trunc(pi/8 - TurnAngle * 4 / pi) & 7 (0xa0f610). An angle at the middle of
        // the step for a drawn trunc t in -12 .. 12 (every octant, both signs) three times in four, and the value +0x8c
        // 0 or 0.5 (the rule's two cases) two times in three; otherwise the laid fields.
        const bool phaseAngle = rng() % 4 != 0;
        const float angle = (0.39269909f - (float(int32_t(rng() % 25) - 12) + 0.5f)) * 3.1415927f / 4.0f;
        const unsigned phaseValue = rng() % 3; // 0: 0.0, 1: 0.5, 2: as laid
        // case 235: half the time the events laid as one property whose key is asked for (found), else as drawn
        std::string propKey;
        if (c.face == 2 && c.slot == 35 && pick % 2) {
            propKey = text.substr(0, 20);
            if (propKey.empty()) propKey = "k";
            s.events = propKey + "=" + value.substr(0, 20);
        }
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartRes();
            std::mt19937 fill(layout);
            Lay(ctors[side], s, fill);
            for (unsigned i = 0; i < kTargets; ++i) gKinds[i] = kinds[i], gChain[i] = chain[i];
            std::memcpy(gTargetAnswers, valid, sizeof(valid));
            LayChannels(channels);
            if (c.slot == 28 && c.face == 2) gRes[0xbc] = pruneFlag ? uint8_t(1 + layout % 255) : 0;
            if (c.slot == 32 && c.face == 2)
                for (unsigned i = 0; i < 4; ++i) Put(gRes + 0xc + 4 * i, key[i]);
            if (c.slot == 43 && c.face == 2) {
                if (phaseAngle) Put(gRes + 0x9c, FloatWord(angle));
                if (phaseValue < 2) Put(gRes + 0x8c, FloatWord(phaseValue ? 0.5f : 0.0f));
            }
            std::memcpy(gText, text.c_str(), text.size() + 1);
            std::memcpy(gText + 0x100, value.c_str(), value.size() + 1);
            uint8_t *const self = gRes + kOwnFaceAt[c.face];
            Blob &b = out[side];
            Blob got; // the call's own words, in room made before the allocators are armed
            got.reserve(64);
            const unsigned index = s.targets ? a0 % (s.targets + 1) : a0;
            Ended(b, [&] {
                switch (c.face * 100 + c.slot) {
                case 0: case 100: { // QueryInterface
                    Put(gArea + 0x100, 0x5e771e00u);
                    got.push_back(CallAt<uint32_t>(self, 0, iid, reinterpret_cast<void **>(gArea + 0x100)) & 0xff);
                    got.push_back(RecVt(Word(gArea + 0x100)));
                    break;
                }
                case 1: case 101: got.push_back(CallAt<uint32_t>(self, 1)); break;
                case 102: // Release (0xa0fb27's thunk), the count kept off 1 (no delete of the laid object)
                    if (Word(gRes + 4) == 1) Put(gRes + 4, 2 + pick % 5);
                    got.push_back(CallAt<uint32_t>(self, 2));
                    break;
                case 235: { // GetProperty: a key from the laid events half the time; the out string logs what it copies
                    if (!propKey.empty()) std::memcpy(gText, propKey.c_str(), propKey.size() + 1);
                    gFakes[11].Set(17, "p", 0, &PropertyOut);
                    // void (no answer: eax is what the body left), so only the out string's calls are compared
                    CallAt<void>(self, 35, static_cast<const char *>(gText), static_cast<void *>(&gFakes[11]));
                    break;
                }
                case 104: {
                    auto *const info = static_cast<cPersistTypeInfo *>(CallAt<void *>(self, 4, gArea + 0x100));
                    got.push_back(Rec(P(info))), got.push_back(info->mTypeId), got.push_back(info->mVersion);
                    got.push_back(Rec(P(info->mName)));
                    break;
                }
                case 106: case 107: case 124: got.push_back(Rec(P(CallAt<void *>(self, c.slot)))); break;
                case 109: got.push_back(Rec(P(CallAt<void *>(self, 9, static_cast<void *>(gArea + 0x80))))); break;
                case 116: CallAt<void>(self, 16, a0); break;
                case 118: case 119: {
                    const char *const r = CallAt<const char *>(self, c.slot);
                    got.push_back(r ? 1 : 0);
                    if (r) LogText(r);
                    break;
                }
                case 122: {
                    uint32_t *const words = reinterpret_cast<uint32_t *>(gArea + 0x100);
                    for (unsigned i = 0; i < 4; ++i) words[i] = 0xa5a5a5a5u;
                    got.push_back(Rec(P(CallAt<void *>(self, 22, static_cast<void *>(words)))));
                    for (unsigned i = 0; i < 4; ++i) got.push_back(words[i]);
                    break;
                }
                case 123: got.push_back(CallAt<uint32_t>(self, 23) & 0xff); break;
                case 200: CallAt<void>(self, 0, static_cast<const char *>(gText)); break; // the name (+0x3c)
                case 229: // the held object: a counted one (3 and 4 are those Lay holds), or none
                    CallAt<void>(self, 29, static_cast<void *>(pick % 4 ? gCounted[pick % 5] : nullptr));
                    break;
                case 201: { // with text the image returns what FromChar left in eax (undefined, no caller reads it): only the
                            // null-text answer is compared
                    const auto answer = Rec(P(CallAt<void *>(self, 1, pick % 5 ? gText : nullptr)));
                    got.push_back(pick % 5 ? decltype(answer){} : answer);
                    break;
                }
                case 202: CallAt<void>(self, 2, gText, static_cast<const char *>(pick % 4 ? gText + 0x100 : nullptr)); break;
                case 203: case 204: case 206: case 207: case 208: case 209: case 210: case 211: case 212: case 213:
                    CallAt<void>(self, c.slot, f);
                    break;
                case 205: case 214: case 230: CallAt<void>(self, c.slot, a0); break;
                case 215: CallAt<void>(self, 15, static_cast<void *>(pick % 3 ? &gFakes[2] : nullptr)); break;
                case 216: case 217: case 260: got.push_back(Rec(P(CallAt<void *>(self, c.slot)))); break;
                case 218: CallAt<void>(self, 18, static_cast<void *>(&gT[a0 % kTargets])); break;
                case 219:
                    if (s.targets) CallAt<void>(self, 19, uint32_t(index % s.targets));
                    break;
                case 220: case 221:
                    // the index unchecked (the vector's word read as it is): past the end it reads past the vector, so
                    // only indexes inside it are drawn
                    if (s.targets) got.push_back(Rec(P(CallAt<void *>(self, c.slot, uint32_t(index % s.targets)))));
                    break;
                // a start from 0 to the count (the walks read slot 20 / 21 unchecked from it: a negative start would read
                // before the vector, so none is drawn)
                case 222: case 223:
                    if (s.targets) got.push_back(Rec(P(CallAt<void *>(self, c.slot, a1 % 4, int32_t(index)))));
                    break;
                case 224: case 225:
                    if (s.targets) got.push_back(Rec(P(CallAt<void *>(self, c.slot, int32_t(index)))));
                    break;
                case 226: case 227: CallAt<void>(self, c.slot, uint8_t(a0)); break;
                case 228: CallAt<void>(self, 28); break;
                case 231: CallAt<void>(self, 31, uint8_t(a0 & 1), uint8_t(pick)); break;
                case 232: {
                    uint32_t *const words = reinterpret_cast<uint32_t *>(gArea + 0x100);
                    words[0] = words[1] = 0xa5a5a5a5u;
                    got.push_back(Rec(P(CallAt<uint32_t *>(self, 32, words)))), got.push_back(words[0]);
                    got.push_back(Rec(words[1]));
                    break;
                }
                case 233: case 234: {
                    const char *const r = CallAt<const char *>(self, c.slot);
                    got.push_back(Rec(P(r)));
                    if (r) LogText(r);
                    break;
                }
                case 236: case 237: case 239: case 240: case 241: case 242: case 244: case 245: case 246: case 247:
                    got.push_back(FloatWord(CallAt<float>(self, c.slot)));
                    break;
                case 243: got.push_back(FloatWord(CallAt<float>(self, 43, uint8_t(a0 & 1)))); break;
                case 238: case 248: case 251: case 252: case 256: case 261: got.push_back(CallAt<uint32_t>(self, c.slot)); break;
                case 249: {
                    const uint32_t first = Word(gRes + 0xb0);
                    // the word just past the count when there is room (the walk reads up to TargetCount inclusive, and
                    // with no targets not at all), else a target's, a fake's or none
                    const void *const target = s.room && (pick % 4 == 0 || !s.targets) ? Ptr(Word(Ptr(first + 4 * s.targets)))
                                               : pick % 3 && s.targets ? Ptr(Word(Ptr(first + 4 * (index % s.targets))))
                                               : pick % 2        ? static_cast<const void *>(&gT[a0 % kTargets])
                                                                 : static_cast<const void *>(gArea);
                    got.push_back(CallAt<uint32_t>(self, 49, target));
                    break;
                }
                case 250: got.push_back(CallAt<uint32_t>(self, 50, a1)); break;
                case 253: case 254: case 257: case 258: case 259: got.push_back(CallAt<uint32_t>(self, c.slot) & 0xff); break;
                case 255: got.push_back(CallAt<uint32_t>(self, 55, pick % 4 ? a0 : pick) & 0xff); break;
                default: ctx.Fail("slot %u.%u has no case", c.face, c.slot);
                }
            });
            b.insert(b.end(), got.begin(), got.end());
            for (const std::vector<uint32_t> &list : gLists) { // what is left of each target's channels
                b.push_back(uint32_t(list.size()));
                b.insert(b.end(), list.begin(), list.end());
            }
            Dump(b);
            EdEvents(b);
            EndSide(b);
        }
        paths.Hit(c.face);
        if (s.targets) paths.Hit(3);
        if (!s.vector) paths.Hit(4);
        if (c.face == 2 && c.slot == 28) {
            if (gRemoved[0]) paths.Hit(5);
            if (gRemoved[1]) paths.Hit(6);
            if (!pruneFlag) paths.Hit(8);
            bool kept = false;
            for (unsigned t = 0; t < s.targets && t < kTargets; ++t)
                for (const uint32_t ch : gLists[t]) kept |= IsDetailName(gChannels[ch].name);
            if (kept && pruneFlag) paths.Hit(7);
        }
        if (c.face == 2 && c.slot == 55) {
            for (unsigned t = 0; t < s.targets && t < kTargets; ++t) // a target asked with a true low byte
                if (chain[t] & 0xff) {
                    paths.Hit(9);
                    break;
                }
        }
        if (!svcfx::Same(ctx, out[0], out[1], "own slots", seed)) return;
    }
    paths.Check(ctx, "own slots");
}

// The status entries this test covers that the code above names only by slot (lane 261124q; guard.py looks for
// each RVA): the face bodies, their vtordisp thunks and the virtual base's thunks, called through our tables:
// 0xa0f4c6 0xa0fb27 (lane 261124t: face slot 35's and the virtual base's Release thunks)
// 0xa0f193 0xa0f1a0 0xa0f250 0xa0f25e 0xa0f270 0xa0f29d 0xa0f2a5 0xa0f2b0 0xa0f330 0xa0f3bc 0xa0f3d0 0xa0f4fd
// 0xa0f510 0xa0f562 0xa0f589 0xa0f5a0 0xa0f5a9 0xa0f5c0 0xa0f5cb 0xa0f5f4 0xa0f604 0xa0f6f2 0xa0f706 0xa0f716
// 0xa0f720 0xa0f788 0xa0f7f6 0xa0fb35 0xa0fc04 0xa101ee 0xa10200 0xa1027a 0xa102b7 0xa102f5 0xa10326 0xa1033a
// 0xa10350 0xa10397 0xa103dc 0xa103f0 0xa103fb 0xa10435 0xa1046e 0xa10480 0xa10486 0xa1048e 0xa104a0 0xa10520
// 0xa10594 0xa105af 0xa105c0 0xa105c9 0xa105e4
