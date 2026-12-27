// nTSSG::cVideoBroadcastManager (lane 261123i): two scripted tests on an object each side builds itself (the original
// side with the image's constructor 0x2a9ca0 or factory 0x2ab880, ours with the hook rows' entries).
//   - VideoBroadcastManager_Slots: every slot of the four tables (6 + 9 + 4 + 6) called through the object's own
//     vtables: the image's tables, adjustor thunks and bodies on the original side, our compiler's on ours.
//   - VideoBroadcastManager_Entries: the fourteen hooked RVAs called directly (ctx.Original) against the hook rows'
//     entries, `this` the face each body takes (the object; the manager face +8; the message face +0xc); the factory
//     and the class id too.
// The channel (lane 261124e: the real class) has nine members stood in on both sides (StandIn: the image's at their RVAs,
// ours over our members); its ended and stopping getters (0x3bd8f0, 0x3bd900: folded, inline in ours) read the class's
// own bytes, which the test draws, so their former events are gone from both sides alike. Initialize 0x2ac040 stood in
// on both sides (StandIn: at its RVA and over our body, lane 261124g; tested in tests/sg_video_broadcast_settings.cpp):
// logs; once: the two services set, counted, and the initialised byte. The settings reader 0x2acc80 (tests/sg_video_broadcast_settings.cpp) stood
// in on both sides (StandIn: at its RVA and over our member), logging the object and the key. KeyFromFileName 0x2ab5e0 runs (lane 261124a: ours since; its own
// fakes, FakeName, FakeMapSegment and FakeExtensionMap, from the fixture). The message-id walk
// 0x1c081e stood in on both sides (StandIn). The image's operator new is the heap's; the allocator service it caches is
// a fake on the heap (ReadSettings' key vector).
// Per trial a script (the same on both sides): an AddRef (count 0 to 1), then drawn calls: AddRef, Release (while the
// count stays above 1), RemoveRef (likewise), RefCount, QueryInterface (1, the three iids, others) through any face;
// Initialize, ReadSettings (a fake segment or none), Shutdown, TuneReceiver and DetachReceiver (receivers 0-9 by
// station names, "tvstation_none" and one without a channel among them), HasChannel; DoMessage (the timer message or
// another type, a station's name); the converter's three slots; (entries) FindChannel and ClearChannels; and two of the
// test's own: a fake channel put in the map (as Initialize's 0x2aa5f0 would) under a station's key or a drawn one, and
// a channel's state redrawn. Then the end: Releases down to deletion, slot 3 with flag 1 or 0, or (entries) the
// destructor alone.
// Compared after each call: the answer (al for the bools), the out words, the object's words (our tables as the
// image's, the fakes as tags), the message-id set's and the channel map's entries, the settings string's words, every
// fake's count and calls in order (deletes among them, with their sizes); at the end the deletes and the object when kept.
// Narrowing (beyond what the game ensures, docs/lane/test.md): the message always has the standard face and a string
// (the original calls through an unchecked null otherwise; both are marked ORIGINAL-BUG in the source).
#include "sg_video_broadcast_fx.h"

#include "rz/MiscHelpersB.h"

#include <iterator>
#include <map>
#include <set>

namespace {

using namespace vbfx;
using Mgr = nTSSG::cVideoBroadcastManager;
using ChannelRef = cRZAutoRefCount<nTSSG::cVideoBroadcastChannel>;
using ChannelMap = std::map<uint32_t, ChannelRef>;

#define VB_MGR_TABLES(X)                                                                                                 \
    X(MgrUnknown, "??_7cVideoBroadcastManager@nTSSG@@6BcRZUnknown@@@", 0xdb35f4)                                      \
    X(MgrManager, "??_7cVideoBroadcastManager@nTSSG@@6BcIVideoBroadcastManager@1@@", 0xdb3610)                          \
    X(MgrMessage, "??_7cVideoBroadcastManager@nTSSG@@6BcIGZMessageTarget2@@@", 0xdb3638)                                \
    X(MgrConverter, "??_7cVideoBroadcastManager@nTSSG@@6BcIGZFileNameToResKeyConverter@@@", 0xdb364c)
VTFACES_TABLES(VB_MGR_TABLES);

uint8_t *gMgr;      // the object under test
uint32_t gOut[4];   // out words
uint32_t gInitAnswer;

uint32_t MNorm(uint32_t w)
{
    w = VTFACES_MAP(VB_MGR_TABLES, w, w);
    if (gMgr && w >= P(gMgr) && w < P(gMgr) + Mgr::kSize) return 0x0b000000u + (w - P(gMgr));
    if (w >= P(gOut) && w < P(gOut) + sizeof gOut) return 0x0e000000u + (w - P(gOut));
    for (unsigned i = 0; i < kChannels; ++i)
        if (w == P(static_cast<cIGZUnknown *>(&gChannels[i]))) return 0x0f000070u + i;
    for (unsigned i = 0; i < kServices; ++i)
        if (w == P(static_cast<cIGZUnknown *>(&gServices[i]))) return 0x0f000080u + i;
    for (unsigned i = 0; i < kSegments; ++i)
        if (w == P(&gSegments[i])) return 0x0f000090u + i;
    if (w == P(&gString)) return 0x0f0000a0u;
    if (w == P(&gMessage)) return 0x0f0000a1u;
    return w;
}

ChannelMap &MapOf(uint8_t *obj) { return *reinterpret_cast<ChannelMap *>(obj + 0x28); }
std::set<uint32_t> &SetOf(uint8_t *obj) { return *reinterpret_cast<std::set<uint32_t> *>(obj + 0x20); }

// ---- the stand-ins ----
bool __fastcall StandInitialize(void *face, void *)
{
    Ev(kEvInitialize, MNorm(P(face)));
    uint8_t *const obj = static_cast<uint8_t *>(face) - 8;
    if (!obj[0x14]) {
        for (unsigned i = 0; i < kServices; ++i) {
            auto *const slot = reinterpret_cast<cIGZUnknown **>(obj + 0x18 + 4 * i);
            if (!*slot) {
                gServices[i].AddRef();
                *slot = &gServices[i];
            }
        }
        obj[0x14] = 1;
    }
    return gInitAnswer & 1;
}
void __fastcall StandReadOne(void *self, void *, const cGZPersistResourceKey *key)
{
    Ev(kEvReadOne, MNorm(P(self)), key->type, key->instance);
    Log(key->group), Log(key->resource);
}
void __fastcall StandWalk6(void *self, void *, uint32_t arg, void *obj)
{
    Ev(kEvWalk6, MNorm(P(self)), MNorm(arg), MNorm(P(obj)));
    for (uint32_t id : *reinterpret_cast<std::set<uint32_t> *>(self)) Log(id);
}
void OnDelete(void *block)
{
    Ev(kEvDelete, block == gMgr ? 0xb0 : 0xc0);
}

// ---- the dumps ----
void DumpManager(Blob &b, uint8_t *obj)
{
    // The padding (+0x15-0x17, +0x53) is the allocator's on the factory's path: not compared.
    for (uint32_t at = 0; at < 0x20; at += 4) b.push_back(at == 0x14 ? Word(obj, at) & 0xff : MNorm(Word(obj, at)));
    const std::set<uint32_t> &ids = SetOf(obj);
    b.push_back(Word(obj, 0x24));
    for (uint32_t id : ids) b.push_back(id);
    const ChannelMap &channels = MapOf(obj);
    b.push_back(Word(obj, 0x2c));
    for (const auto &[key, ch] : channels) b.push_back(key), b.push_back(MNorm(P(ch.Get())));
    for (uint32_t at = 0x30; at < Mgr::kSize; at += 4) b.push_back(at == 0x50 ? Word(obj, at) & 0xffffff : MNorm(Word(obj, at)));
}
void DumpManagerFakes(Blob &b)
{
    for (const FakeChannel &c : gChannels)
        b.push_back(uint32_t(c.refs)), b.push_back(c.playing | c.mPlayOnce << 1 | c.mDontRestart << 2), b.push_back(c.receivers);
    for (const FakeSource &s : gServices) b.push_back(uint32_t(s.refs));
    for (const FakeSegment &s : gSegments) b.push_back(uint32_t(s.refs));
    b.push_back(uint32_t(gString.refs)), b.push_back(uint32_t(gMessage.refs));
    b.push_back(gEventCount);
    for (unsigned i = 0; i < gEventCount; ++i) b.push_back(gEvents[i]);
    gEventCount = 0;
}

// ---- the script ----
enum Op : uint8_t {
    kAddRef, kRelease, kRemoveRef, kRefCount, kQuery, kInitialize, kRead, kShutdown, kTune, kDetach, kHas, kMessage,
    kIsResource, kKeyFromFile, kFileFromKey, kFind, kClear, kAddChannel, kRedraw, kOps
};
enum PathId : unsigned {
    pAddRef, pRelease, pRemoveRef, pRefCount, pQueryHit, pQueryMiss, pFaceMgr, pFaceMsg, pFaceConv, pInitialize,
    pReadNone, pReadEmpty, pReadKeys, pReadSettingsKey, pShutdownOn, pShutdownOff, pShutdownChannels, pTuneNone,
    pTuneUnknown, pTuneMove, pTuneAdd, pTuneRefused, pDetachHit, pDetachMiss, pHasYes, pHasNo, pMsgOther, pMsgUnknown,
    pMsgAdvance, pMsgStop, pMsgStart, pIsResource, pNotResource, pKeyFromFile, pFileFromKey, pFindHit, pFindMiss,
    pClearSome, pClearPlaying, pClearNone, pCreate, pEndRelease, pEndFreed, pEndKept, pEndDestruct, kPaths
};
const char *const kPathNames[kPaths] = {
    "AddRef", "Release (kept)", "RemoveRef", "RefCount", "QueryInterface (a face)", "QueryInterface (none)",
    "through the manager face", "through the message face", "through the converter face", "Initialize",
    "ReadSettings (no segment)", "ReadSettings (no keys)", "ReadSettings (keys)", "ReadSettings (a settings key)",
    "Shutdown (initialised)", "Shutdown (not)", "Shutdown (channels)", "TuneReceiver (none)", "TuneReceiver (unknown)",
    "TuneReceiver (moved)", "TuneReceiver (added)", "TuneReceiver (refused)", "DetachReceiver (found)",
    "DetachReceiver (none)", "HasChannel (yes)", "HasChannel (no)", "DoMessage (another type)", "DoMessage (unknown)",
    "DoMessage (advanced)", "DoMessage (stopped)", "DoMessage (started)", "IsResourceFileName (yes)",
    "IsResourceFileName (no)", "KeyFromFileName", "FileNameFromKey", "FindChannel (found)", "FindChannel (none)",
    "ClearChannels (some)", "ClearChannels (a playing one)", "ClearChannels (none)", "the factory",
    "deleted by Release", "slot 3 (1)", "slot 3 (0)", "destructor"};

struct Step {
    Op op;
    uint32_t face; // cIGZUnknown's slots: 0 the object, 1 +8, 2 +0xc, 3 +0x10
    uint32_t a[4];
};

struct Entries {
    void *ctor, *dtor, *deleting, *query, *create, *classId, *find, *clear, *read, *shutdown, *tune, *detach, *has,
        *message;
};
template <typename T> void *Code(T fn) { return reinterpret_cast<void *>(fn); }

FakeChannel *FakeOf(const ChannelRef &ref)
{
    for (FakeChannel &c : gChannels)
        if (ref.Get() == &c) return &c;
    return nullptr;
}

void RunSide(Blob &b, bool entries, const Entries &e, const Step *steps, unsigned count, unsigned end, bool create,
             uint32_t seed, Paths<kPaths> *paths)
{
    std::mt19937 draw(seed * 3 + 2), fill(seed * 7 + 5);
    StartManagerSide(draw);
    StartKeySide(draw);
    gInitAnswer = draw();
    shape::DeleteRecorder deletes;
    deletes.Hook(&OnDelete);
    deletes.Begin();
    uint8_t *obj;
    if (create) {
        const uint32_t face = reinterpret_cast<uint32_t(__cdecl *)()>(e.create)();
        obj = reinterpret_cast<uint8_t *>(face - 8);
        b.push_back(face != 0);
        if (paths) paths->Hit(pCreate);
    } else {
        obj = static_cast<uint8_t *>(::operator new(Mgr::kSize));
        for (uint32_t at = 0; at < Mgr::kSize; at += 4) *reinterpret_cast<uint32_t *>(obj + at) = fill() % 2 ? 0 : fill();
        CallFn(e.ctor, obj, 0, nullptr);
    }
    gMgr = obj;
    b.push_back(reinterpret_cast<uint32_t(__cdecl *)()>(e.classId)());
    DumpManager(b, obj);
    DumpManagerFakes(b);
    uint8_t *const faces[4] = {obj, obj + 8, obj + 0xc, obj + 0x10};
    for (unsigned i = 0; i < count; ++i) {
        const Step &s = steps[i];
        const uint32_t *const a = s.a;
        Op op = s.op;
        if ((op == kRelease || op == kRemoveRef) && Word(obj, 4) < 2) op = kAddRef;
        if (!entries && (op == kFind || op == kClear)) op = op == kFind ? kHas : kShutdown;
        gOut[0] = gOut[1] = gOut[2] = gOut[3] = 0x5a5a5a5a;
        // What the call will meet (the paths).
        ChannelMap &map = MapOf(obj);
        const bool initialised = obj[0x14] != 0, hadChannels = !map.empty();
        bool anyPlaying = false;
        for (const auto &kv : map) anyPlaying |= FakeOf(kv.second) && FakeOf(kv.second)->playing;
        b.push_back(0x5300u | op);
        uint32_t r = 0, w[4] = {};
        char kind = 'd';
        const char *const name = kStationNames[a[1] % kStationCount];
        const uint32_t receiver = a[2] % 10;
        PathId path = kPaths;
        auto channelOf = [&](const char *n) -> FakeChannel * {
            const auto it = map.find(Mgr::KeyOf(n));
            return it == map.end() ? nullptr : FakeOf(it->second);
        };
        switch (op) {
        case kAddRef: r = vtfaces::CallSlot(faces[s.face], 1, 0, w), path = pAddRef; break;
        case kRelease: r = vtfaces::CallSlot(faces[s.face], 2, 0, w), path = pRelease; break;
        case kRemoveRef: r = vtfaces::CallSlot(obj, 4, 0, w), path = pRemoveRef; break;
        case kRefCount: r = vtfaces::CallSlot(obj, 5, 0, w), path = pRefCount; break;
        case kQuery:
            w[0] = a[0], w[1] = P(gOut);
            r = entries ? CallFn(e.query, obj, 2, w) : vtfaces::CallSlot(faces[s.face], 0, 2, w);
            kind = 'b';
            path = (r & 0xff) ? pQueryHit : pQueryMiss;
            break;
        case kInitialize: r = vtfaces::CallSlot(faces[1], 3, 0, w), kind = 'b', path = pInitialize; break;
        case kRead: {
            const unsigned which = a[0] % (kSegments + 1);
            FakeSegment *const seg = which < kSegments ? &gSegments[which] : nullptr;
            w[0] = P(seg);
            r = entries ? CallFn(e.read, faces[1], 1, w) : vtfaces::CallSlot(faces[1], 4, 1, w);
            kind = 'b';
            path = !seg ? pReadNone : seg->keyCount ? pReadKeys : pReadEmpty;
            if (paths && seg)
                for (unsigned k = 0; k < seg->keyCount; ++k)
                    if (seg->keys[k].group == Mgr::kSettingsGroup) paths->Hit(pReadSettingsKey);
            break;
        }
        case kShutdown:
            r = entries ? CallFn(e.shutdown, faces[1], 0, w) : vtfaces::CallSlot(faces[1], 5, 0, w);
            kind = 'b';
            path = initialised ? pShutdownOn : pShutdownOff;
            if (paths && initialised && hadChannels) paths->Hit(pShutdownChannels);
            break;
        case kTune: {
            FakeChannel *const target = channelOf(name);
            if (a[1] % kStationCount == 0) path = pTuneNone;
            else if (!target) path = pTuneUnknown;
            else {
                path = pTuneAdd;
                for (const auto &kv : map) {
                    FakeChannel *const other = FakeOf(kv.second);
                    if (other && other != target && HasBit(*other, receiver)) {
                        path = pTuneMove;
                        break;
                    }
                }
                if (!target->addAnswer && paths) paths->Hit(pTuneRefused);
            }
            w[0] = receiver, w[1] = P(name);
            r = entries ? CallFn(e.tune, faces[1], 2, w) : vtfaces::CallSlot(faces[1], 6, 2, w);
            kind = 'b';
            break;
        }
        case kDetach: {
            path = pDetachMiss;
            for (const auto &kv : map)
                if (FakeOf(kv.second) && HasBit(*FakeOf(kv.second), receiver)) path = pDetachHit;
            w[0] = receiver;
            r = entries ? CallFn(e.detach, faces[1], 1, w) : vtfaces::CallSlot(faces[1], 7, 1, w);
            kind = 'b';
            break;
        }
        case kHas:
            path = channelOf(name) ? pHasYes : pHasNo;
            w[0] = P(name);
            r = entries ? CallFn(e.has, faces[1], 1, w) : vtfaces::CallSlot(faces[1], 8, 1, w);
            kind = 'b';
            break;
        case kMessage: {
            gMessage.type = a[0] % 4 ? Mgr::kTimerMessage : a[0] % 8 == 4 ? a[3] : Mgr::kTimerMessage ^ 1;
            gString.text = name;
            FakeChannel *const ch = channelOf(name);
            path = gMessage.type != Mgr::kTimerMessage ? pMsgOther
                   : !ch                               ? pMsgUnknown
                   : ch->playing                       ? pMsgAdvance
                   : ch->HasEnded() || ch->IsStopping()       ? pMsgStop
                                                       : pMsgStart;
            w[0] = P(&gMessage);
            r = entries ? CallFn(e.message, faces[2], 1, w) : vtfaces::CallSlot(faces[2], 3, 1, w);
            kind = 'b';
            break;
        }
        case kIsResource: {
            FakeSegment &seg = gSegments[a[0] % kSegments];
            path = seg.hasResources ? pIsResource : pNotResource;
            w[0] = P(&gString), w[1] = P(&seg);
            r = vtfaces::CallSlot(faces[3], 3, 2, w), kind = 'b';
            break;
        }
        case kKeyFromFile:
            // KeyFromFileName 0x2ab5e0 itself (lane 261124a; tests/sg_video_broadcast_keys.cpp tests it whole).
            gName.text = kFileNames[a[1] % kFileNameCount];
            gMapSegment.hasMap = a[3] % 6 != 0;
            w[0] = P(&gName), w[1] = P(gOut), w[2] = P(&gMapSegment);
            r = vtfaces::CallSlot(faces[3], 4, 3, w), kind = 'b', path = pKeyFromFile;
            break;
        case kFileFromKey:
            w[0] = P(gOut), w[1] = P(&gString), w[2] = a[3], w[3] = P(&gSegments[a[0] % kSegments]);
            r = vtfaces::CallSlot(faces[3], 5, 4, w), kind = 'b', path = pFileFromKey;
            break;
        case kFind: {
            const uint32_t key = a[0] % 3 ? Mgr::KeyOf(name) : a[3];
            path = map.count(key) ? pFindHit : pFindMiss;
            w[0] = key;
            r = CallFn(e.find, obj, 1, w);
            break;
        }
        case kClear:
            path = hadChannels ? pClearSome : pClearNone;
            if (paths && anyPlaying) paths->Hit(pClearPlaying);
            r = CallFn(e.clear, obj, 0, w), kind = 'v';
            break;
        case kAddChannel: {
            FakeChannel &c = gChannels[a[0] % kChannels];
            const uint32_t key = a[0] % 5 ? Mgr::KeyOf(kStationNames[1 + a[3] % (kStationCount - 2)]) : a[3];
            map.try_emplace(key, static_cast<nTSSG::cVideoBroadcastChannel *>(&c));
            break;
        }
        case kRedraw: {
            FakeChannel &c = gChannels[a[0] % kChannels];
            c.playing = a[3] & 1, c.mPlayOnce = a[3] >> 1 & 1, c.mDontRestart = a[3] >> 2 & 1, c.addAnswer = (a[3] >> 3 & 3) != 0;
            c.receivers = a[3] >> 8 & 0xff;
            break;
        }
        default: break;
        }
        b.push_back(kind == 'b' ? r & 0xff : kind == 'v' ? 0 : MNorm(r));
        for (uint32_t o : gOut) b.push_back(MNorm(o));
        DumpManager(b, obj);
        DumpManagerFakes(b);
        if (paths) {
            if (path != kPaths) paths->Hit(path);
            if (!entries && (op == kAddRef || op == kRelease || op == kQuery) && s.face)
                paths->Hit(PathId(pFaceMgr + s.face - 1));
        }
    }
    // The end.
    uint32_t r = 0, w[1] = {end == 1 ? 1u : 0u};
    switch (end) {
    case 0:
        while (Word(obj, 4) > 1) b.push_back(vtfaces::CallSlot(obj, 2, 0, w));
        r = vtfaces::CallSlot(obj, 2, 0, w);
        break;
    case 1:
    case 2: r = MNorm(entries ? CallFn(e.deleting, obj, 1, w) : vtfaces::CallSlot(obj, 3, 1, w)); break;
    default: CallFn(e.dtor, obj, 0, w); break;
    }
    deletes.End();
    b.push_back(r);
    b.push_back(uint32_t(deletes.Count()));
    for (int i = 0; i < deletes.Count(); ++i)
        b.push_back(deletes.At(i).block == obj ? 0x0b000000u : 0x0c000000u), b.push_back(deletes.At(i).size);
    const bool freed = deletes.Deleted(obj);
    DumpManagerFakes(b);
    deletes.Release();
    if (!freed) ::operator delete(obj);
    gMgr = nullptr;
    if (paths) paths->Hit(PathId(pEndRelease + end));
}

void Run(difftest::Context &ctx, bool entries, const Entries (&e)[2], const char *what)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    // Initialize 0x2ac040 (lane 261124g: ours since, tested in tests/sg_video_broadcast_settings.cpp): the image's at its
    // RVA and our body (the +8 face's slot 3).
    Mgr probe;
    shape::StandIn initialize(
        0x2ac040u,
        shape::VirtualMemberCode(&nTSSG::cIVideoBroadcastManager::Initialize,
                                 *reinterpret_cast<void *const *const *>(static_cast<nTSSG::cIVideoBroadcastManager *>(&probe))),
        &StandInitialize);
    shape::StandIn readOne(0x2acc80, &Mgr::ReadBroadcastSettings, &StandReadOne);
    ChannelStandIns channels;
    shape::StandIn walk6(0x1c081e, &MessageIdSet::RemoveNotifications, &StandWalk6);
    FakeAllocatorService allocator(ctx);
    Paths<kPaths> paths{kPathNames};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed * 5 + 1);
        Step steps[64];
        const unsigned count = 8 + rng() % 56;
        for (unsigned i = 0; i < count; ++i) {
            Step &s = steps[i];
            // One in four a channel put in (the map fills early), else any.
            s.op = i == 0 ? kAddRef : rng() % 4 == 0 ? kAddChannel : Op(rng() % kOps);
            s.face = rng() % 4;
            for (uint32_t &x : s.a) x = rng();
            if (s.op == kQuery) {
                const uint32_t iids[] = {1, Mgr::kMessageTargetIid, cIGZFileNameToResKeyConverter::kIid,
                                         nTSSG::cIVideoBroadcastManager::kIid, 0, Mgr::kClassId};
                s.a[0] = rng() % 6 ? iids[rng() % std::size(iids)] : rng();
            }
        }
        const unsigned end = rng() % (entries ? 4 : 3);
        const bool create = entries && rng() % 3 == 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            out[side].reserve(1u << 18);
            RunSide(out[side], entries, e[side], steps, count, end, create, seed, side == 0 ? &paths : nullptr);
        }
        if (!Same(ctx, out[0], out[1], what, seed)) return;
    }
    const uint64_t skip = entries ? (1ull << pFaceMgr | 1ull << pFaceMsg | 1ull << pFaceConv)
                                  : (1ull << pEndDestruct | 1ull << pCreate | 1ull << pFindHit | 1ull << pFindMiss |
                                     1ull << pClearSome | 1ull << pClearPlaying | 1ull << pClearNone);
    paths.Check(ctx, what, skip);
}

Entries Image(difftest::Context &ctx)
{
    Entries e;
    e.ctor = ctx.Original<void *>(0x2a9ca0), e.dtor = ctx.Original<void *>(0x2a9db0);
    e.deleting = ctx.Original<void *>(0x2a9ea0), e.query = ctx.Original<void *>(0x2adab0);
    e.create = ctx.Original<void *>(0x2ab880), e.classId = ctx.Original<void *>(0x2ab8e0);
    e.find = ctx.Original<void *>(0x2ab8f0), e.clear = ctx.Original<void *>(0x2adb20);
    e.read = ctx.Original<void *>(0x2acb70), e.shutdown = ctx.Original<void *>(0x2adca0);
    e.tune = ctx.Original<void *>(0x2a9fc0), e.detach = ctx.Original<void *>(0x2adbe0);
    e.has = ctx.Original<void *>(0x2abf40), e.message = ctx.Original<void *>(0x2ab4a0);
    return e;
}
Entries Ours()
{
    using A = nTSSG::cVideoBroadcastManagerAdapters;
    Entries e;
    e.ctor = Code(&A::Construct), e.dtor = Code(&A::Destruct), e.deleting = Code(&A::DeletingDestructor);
    e.query = Code(&A::QueryInterface), e.create = Code(&Mgr::Create), e.classId = Code(&Mgr::ClassId);
    e.find = Code(&A::FindChannel), e.clear = Code(&A::ClearChannels), e.read = Code(&A::ReadSettings);
    e.shutdown = Code(&A::Shutdown), e.tune = Code(&A::TuneReceiver), e.detach = Code(&A::DetachReceiver);
    e.has = Code(&A::HasChannel), e.message = Code(&A::DoMessage);
    return e;
}

DIFF_TEST(VideoBroadcastManager_Slots, 0x2a9ca0)
{
    const Entries e[2] = {Image(ctx), Ours()};
    Run(ctx, false, e, "video broadcast manager slots");
}

DIFF_TEST(VideoBroadcastManager_Entries, 0x2a9ca0)
{
    const Entries e[2] = {Image(ctx), Ours()};
    Run(ctx, true, e, "video broadcast manager entries");
}

} // namespace
