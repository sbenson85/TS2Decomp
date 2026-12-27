// nTSSG::cVideoBroadcastChannel (lane 261124e): two scripted tests on a channel each side builds itself (the original
// side with the image's constructor 0x3bc860, ours with the hook row's entry).
//   - VideoBroadcastChannel_Slots: the six slots of its table (cRZUnknown's, slot 3 its own deleting destructor) called
//     through the object's table: the image's 0xdbea3c on the original side, our compiler's on ours; the non-virtual
//     members called as the manager and the settings reader call them, the image's bodies against ours (the members
//     directly, as our callers compile them).
//   - VideoBroadcastChannel_Entries: the hooked RVAs called directly (ctx.Original) against the hook rows' entry points.
// Both also call the image's folded setters and flag reads the channel's callers reach (0x3bdbc0, 0x3bdbd0, 0x3bdbe0,
// 0x3bdc80, 0x3bd8f0, 0x3bd900) against our inline members.
// Per trial a script (the same on both sides): an AddRef (count 0 to 1), the channel's settings written (its key, file
// instance, the four groups, the interval, PickNextKey's state, the show index, the last commercial, the don't-restart
// flag), then drawn steps over every member and the slots. The fakes (tests/sg_video_broadcast_fx.h, "the channel's
// fakes") log every call; the services' presence, every answer, the number of keys per group, the segments' kinds, the
// files' first bytes, the movies' sizes, the cheat flag and the generator's state are drawn per trial. The receivers are
// the real class with their four members stood in; the emitter proxies are the real class (the image's on the original
// side). Then the end: Releases down to deletion, slot 3 with flag 1 (freed) or 0 (kept), or (entries) the destructor
// alone.
// Compared after each step: the answer (al for the bools; none for the void members), the channel's words (our table
// recorded as the image's; the name as its text's FNV; each key list as its keys; the receiver map as its size; words
// pointing into the channel, a receiver, a proxy, a strategy or a fake as their tags), the fakes' counts, every live
// receiver's and proxy's words and every call logged (the deletes of the channel, a receiver or a proxy among them); at
// the end the deletes of the end (the channel, a receiver, a proxy or other, each with its size).
//
// Narrowings (the demands beyond what the game ensures; docs/subsystems/scenegraph.md, the lane's row):
//   (a) BuildLists runs (alone or from Prepare) only with the persist system kept (Prepare keeps it first; the manager's
//       only BuildLists caller is Prepare) and only when each alternative group has no keys or at least as many as its
//       list will hold: 0x3bd720 swaps over the list's whole length (std::swap_ranges), reading past a shorter
//       alternative list's end into the heap (ORIGINAL-BUG; what it reads there is not determined). Other scripts take
//       IsPlaying instead.
//   (b) A segment's OpenRecord always gives a record: 0x3bd558 calls Close on the null record otherwise (ORIGINAL-BUG; a
//       crash on both sides).
//   (c) A file's Read always fills the three bytes (a short read leaves the stack buffer as it was: not determined).
//   (d) A step that can reach PickNextKey's games file (mPlayOnce or state 1) with no persist system kept is Prepare
//       instead (0x3bcd60 calls the null persist system; the settings reader only makes games channels it prepared).
//   (e) cITSGlobals is always there (Open calls it without a null check, as the game's start ensures).
//   (f) PickNextKey's state stays -1, 0, 1 or 2 (any other loops for ever in 0x3bcd60; the image never stores one).
#include "sg_video_broadcast_fx.h"
#include "vt_pairs.h"

#include "gz/cSurfaceDX.h"
#include "gz/cSurfaceLockAsGZBuffer.h"
#include "misc/UtilitiesE.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZRandom.h"
#include "sg/cTextureManager.h"
#include "sg/cTextureUpdateStrategyVideo.h"
#include "sg/cVideoBroadcastChannel.h"

namespace {

using namespace vbfx;
using Channel = nTSSG::cVideoBroadcastChannel;

enum Op : uint8_t {
    kPrepare, kBuildLists, kAddReceiver, kHasReceiver, kRemoveReceiver, kStopReceivers, kOpen, kStart, kStop, kClose,
    kIsPlaying, kAdvance, kPickNextKey, kCreateTexture, kReleaseTexture, kSound, kOpenStream, kRemoveKey, kApplyEmitter,
    kSetSequential, kSetName, kFolded, kConfigure, kAddRef, kRelease, kQuery, kRemoveRef, kRefCount, kOps
};
enum PathId : unsigned {
    pPrepareDone, pPrepareOk, pPrepareNoPersist, pBuildLists, pBuildListsAlt, pAddKnown, pAddRefused, pAddNoMovie,
    pAddStarted, pAddStartRefused, pHas, pHasNot, pRemoveUnknown, pRemoveLast, pRemoveKept, pStopReceivers,
    pOpenNoReceivers, pOpenNoKey, pOpenNoStream, pOpenNoDecoder, pOpenInitFailed, pOpenNoTexture, pOpenPlayRefused,
    pOpenPlayed, pOpenCheatEvent, pStart, pStopPlaying, pStopIdle, pClose, pAdvanceTexture, pAdvanceNone, pPickShow,
    pPickCommercialOne, pPickCommercialRandom, pPickGames, pPickEmpty, pTexMade, pTexNone, pTexFailed, pSoundNone,
    pSoundGiven, pStreamNoPersist, pStreamNoSegment, pStreamFile, pStreamFileNone, pStreamRecord, pStreamRecordNoWrapper,
    pRemoveKeyShow, pRemoveKeyBoth, pRemoveKeyCommercial, pApplyEmitter, pApplyNone, pFolded, pAddRef, pRelease, pQuery, pRemoveRef,
    pRefCount, pEndRelease, pEndFreed, pEndKept, pEndDestruct, kPaths
};
static_assert(kPaths <= 64, "the skip mask's bits");
const char *const kPathNames[kPaths] = {
    "Prepare (done before)", "Prepare (persist system)", "Prepare (none)", "BuildLists", "BuildLists (alternative keys)",
    "AddReceiver (known)", "AddReceiver (no renderer)", "AddReceiver (no movie)", "AddReceiver (started)",
    "AddReceiver (start refused)", "HasReceiver (yes)", "HasReceiver (no)", "RemoveReceiver (unknown)",
    "RemoveReceiver (the last)", "RemoveReceiver (others left)", "StopReceivers", "Open (no receivers)", "Open (no key)",
    "Open (no stream)", "Open (no decoder)", "Open (Init refused)", "Open (no texture)", "Open (Play refused)",
    "Open (played)", "Open (cheat event)", "Start", "Stop (playing)", "Stop (idle)", "Close", "Advance (a texture)",
    "Advance (none)", "PickNextKey (show)", "PickNextKey (the one commercial)", "PickNextKey (a random commercial)",
    "PickNextKey (games file)", "PickNextKey (empty)", "CreateTexture (made)", "CreateTexture (no name, decoder or size)",
    "CreateTexture (no manager or texture)", "SoundOfFirstReceiver (none)", "SoundOfFirstReceiver (given)",
    "OpenStream (no persist system)", "OpenStream (no segment)", "OpenStream (a file)", "OpenStream (no file)",
    "OpenStream (a record)", "OpenStream (no record wrapper)", "RemoveKey (a show)",
    "RemoveKey (a show also a commercial)", "RemoveKey (a commercial)",
    "ApplyEmitter (an emitter)", "ApplyEmitter (none)", "folded setters and flags", "AddRef", "Release (kept)",
    "QueryInterface", "RemoveRef", "RefCount", "deleted by Release", "slot 3 (1)", "slot 3 (0)", "destructor"};

struct Step {
    Op op;
    uint32_t a, b, c;
};

// The hooked RVAs and our entries.
struct Entries {
    void *ctor, *dtor, *deleting, *addReceiver, *pick, *createTexture, *releaseTexture, *sound, *openStream, *hasReceiver,
        *prepare, *buildLists, *isPlaying, *removeKey, *removeReceiver, *start, *setSequential, *setName, *applyEmitter,
        *close, *open, *stop, *stopReceivers, *advance;
    void *folded[6]; // 0x3bdbc0 (+0x64), 0x3bdbd0 (+0x40), 0x3bdbe0 (+0x94), 0x3bdc80 (+0x34), 0x3bd8f0, 0x3bd900
};
template <typename T> void *Code(T fn) { return reinterpret_cast<void *>(fn); }

// Our members as our callers compile them (the slots test) and our inline setters and flags (both tests).
bool __fastcall OurAddReceiver(Channel *self, void *, uint32_t id) { return self->AddReceiver(id); }
bool __fastcall OurPick(Channel *self, void *, cGZPersistResourceKey *out) { return self->PickNextKey(out); }
bool __fastcall OurCreateTexture(Channel *self, void *, const char *name, nTSSG::cIGZVideoDecoder *decoder)
{
    return self->CreateTexture(name, decoder);
}
void __fastcall OurReleaseTexture(Channel *self, void *) { self->ReleaseTexture(); }
bool __fastcall OurSound(Channel *self, void *, void **out) { return self->SoundOfFirstReceiver(out); }
bool __fastcall OurOpenStream(Channel *self, void *, const cGZPersistResourceKey *key, void **out) { return self->OpenStream(key, out); }
bool __fastcall OurHasReceiver(Channel *self, void *, uint32_t id) { return self->HasReceiver(id); }
bool __fastcall OurPrepare(Channel *self, void *) { return self->Prepare(); }
void __fastcall OurBuildLists(Channel *self, void *) { self->BuildLists(); }
bool __fastcall OurIsPlaying(Channel *self, void *) { return self->IsPlaying(); }
void __fastcall OurRemoveKey(Channel *self, void *, const cGZPersistResourceKey *key) { self->RemoveKey(key); }
bool __fastcall OurRemoveReceiver(Channel *self, void *, uint32_t id) { return self->RemoveReceiver(id); }
bool __fastcall OurStart(Channel *self, void *) { return self->Start(); }
void __fastcall OurSetSequential(Channel *self, void *, uint32_t playOnce) { self->SetSequential(uint8_t(playOnce)); }
void __fastcall OurSetName(Channel *self, void *, const cIGZString *name) { self->SetName(*name); }
void __fastcall OurApplyEmitter(Channel *self, void *) { self->ApplyEmitter(); }
bool __fastcall OurClose(Channel *self, void *) { return self->Close(); }
bool __fastcall OurOpen(Channel *self, void *) { return self->Open(); }
bool __fastcall OurStop(Channel *self, void *) { return self->Stop(); }
void __fastcall OurStopReceivers(Channel *self, void *) { self->StopReceivers(); }
void __fastcall OurAdvance(Channel *self, void *) { self->Advance(); }
void __fastcall OurSetInterval(Channel *self, void *, uint32_t n) { self->SetCommercialInterval(n); }
void __fastcall OurSetCommercial(Channel *self, void *, uint32_t g) { self->SetCommercialGroup(g); }
void __fastcall OurSetDontRestart(Channel *self, void *, uint32_t f) { self->SetDontRestart(uint8_t(f)); }
void __fastcall OurSetFile(Channel *self, void *, uint32_t i) { self->SetFileInstance(i); }
uint8_t __fastcall OurHasEnded(Channel *self, void *) { return self->HasEnded(); }
uint8_t __fastcall OurIsStopping(Channel *self, void *) { return self->IsStopping(); }

// cRZRandom's constructor 0x1b8bc8 (ours), stood in on both sides (PickNextKey's generator is seeded from the C
// runtime's clock, which the harness never initialises): the seed logged and the drawn state written.
cRZRandom *__fastcall StandRandom(cRZRandom *self, void *, uint32_t seed)
{
    Log(0x5eed0000u), Log(seed);
    self->mIntegerSeed = gChnRandomSeed;
    self->mRealSeed = int32_t(gChnRandomSeed);
    self->mUnknown = 0;
    return self;
}
// Ours seeds through ConstructAt (seed control's call-site key): stood in the same way.
cRZRandom *__fastcall StandRandomAt(cRZRandom *self, void *, uint32_t seed, uint32_t) { return StandRandom(self, nullptr, seed); }

const Channel &View(const uint8_t *obj) { return *reinterpret_cast<const Channel *>(obj); }
uint32_t ListSize(const uint8_t *obj, uint32_t at) { return (Word(obj, at + 4) - Word(obj, at)) / sizeof(cGZPersistResourceKey); }

void DumpKeys(Blob &b, const uint8_t *obj, uint32_t at)
{
    const uint32_t n = ListSize(obj, at);
    b.push_back(n);
    const auto *keys = reinterpret_cast<const uint32_t *>(uintptr_t(Word(obj, at)));
    for (uint32_t i = 0; i < n * 4; ++i) b.push_back(keys[i]);
}

void DumpObject(Blob &b, const uint8_t *obj)
{
    for (uint32_t at = 0; at < 0x0c; at += 4) b.push_back(ChnNorm(Word(obj, at)));
    const char *const name = View(obj).mName.mString.AsInterface()->ToChar();
    b.push_back(TextHash(name, uint32_t(std::strlen(name))));
    for (uint32_t at = 0x2c; at < 0x4c; at += 4) b.push_back(ChnNorm(Word(obj, at)));
    DumpKeys(b, obj, 0x4c);
    DumpKeys(b, obj, 0x58);
    for (uint32_t at = 0x64; at < 0x8c; at += 4) b.push_back(ChnNorm(Word(obj, at)));
    b.push_back(Word(obj, 0x90)); // the receiver map's size (its nodes are the toolchain's)
    b.push_back(Word(obj, 0x94));
}

void RunSide(Blob &b, bool entries, const Entries &e, const Step *steps, unsigned count, unsigned end, uint32_t seed,
             void *persistCell, Paths<kPaths> *paths)
{
    std::mt19937 draw(seed * 3 + 2), fill(seed * 7 + 5);
    StartChannelSide(draw);
    void **const cell = static_cast<void **>(persistCell);
    *cell = draw() % 3 ? nullptr : &gChnPersist;
    shape::DeleteRecorder deletes;
    deletes.Hook(&ChnOnDelete);
    deletes.Begin(); // the whole side: no block given back before the end (the registries' addresses stay unique)
    auto *const obj = static_cast<uint8_t *>(::operator new(Channel::kSize));
    for (uint32_t at = 0; at < Channel::kSize; at += 4) *reinterpret_cast<uint32_t *>(obj + at) = fill() % 2 ? 0 : fill();
    gChnObj = obj;
    const uint32_t made = CallFn(e.ctor, obj, 0, nullptr);
    b.push_back(ChnNorm(made));
    DumpObject(b, obj);
    Channel &ch = *reinterpret_cast<Channel *>(obj);
    nTSSG::SGString names[2];
    names[0].mString.AsInterface()->FromChar("Channel1");
    names[1].mString.AsInterface()->FromChar("A rather longer channel name, past the small buffer");
    for (unsigned i = 0; i < count; ++i) {
        const Step &s = steps[i];
        Op op = s.op;
        if ((op == kRelease || op == kRemoveRef) && Word(obj, 4) < 2) op = kAddRef;
        if (entries && op >= kAddRef) op = kStart;
        const uint32_t shows = ListSize(obj, 0x4c), commercials = ListSize(obj, 0x58);
        const bool persistKept = ch.mPersist.Get() != nullptr;
        // (d): PickNextKey's games file needs the persist system kept.
        const bool games = ch.mPlayOnce || ch.mState == 1;
        if (games && !persistKept && (op == kPickNextKey || op == kOpen || op == kStart || op == kAddReceiver))
            op = kPrepare;
        // (a): BuildLists only over the kept persist system and alternative lists no shorter than their lists.
        auto altFits = [&](uint32_t had, uint32_t group, uint32_t alt) {
            const uint32_t n = gChnGroupKeys[alt & 7];
            return n == 0 || n >= had + gChnGroupKeys[group & 7];
        };
        const bool listsFit = altFits(shows, ch.mShowGroup, ch.mShowGroupAlt) &&
                              altFits(commercials, ch.mCommercialGroup, ch.mCommercialGroupAlt);
        const bool prepareBuilds = !ch.mPrepared && !gChnFrameworkNull && gChnHasPersist;
        if (op == kBuildLists && (!persistKept || !listsFit)) op = kIsPlaying;
        if (op == kPrepare && prepareBuilds && !listsFit) op = kIsPlaying;
        const bool hadPrepared = ch.mPrepared, hadMovie = ch.mMovie.Get(), hadStream = ch.mStream.Get();
        const bool hadEmitter = ch.mEmitter.Get(), hadTexture = ch.mTexture.Get();
        const uint32_t hadReceivers = Word(obj, 0x90);
        const int32_t hadState = ch.mState;
        unsigned before[kChnEventKinds];
        std::memcpy(before, gChnCalls, sizeof before);
        b.push_back(0x5300u | op);
        uint32_t r = 0, w[4] = {};
        bool isVoid = false, isBool = true;
        static cGZPersistResourceKey key;
        static void *out;
        switch (op) {
        case kPrepare: r = CallFn(e.prepare, obj, 0, w); break;
        case kBuildLists: CallFn(e.buildLists, obj, 0, w), isVoid = true; break;
        case kAddReceiver: w[0] = s.a % 6, r = CallFn(e.addReceiver, obj, 1, w); break;
        case kHasReceiver: w[0] = s.a % 6, r = CallFn(e.hasReceiver, obj, 1, w); break;
        case kRemoveReceiver: w[0] = s.a % 6, r = CallFn(e.removeReceiver, obj, 1, w); break;
        case kStopReceivers: CallFn(e.stopReceivers, obj, 0, w), isVoid = true; break;
        case kOpen: r = CallFn(e.open, obj, 0, w); break;
        case kStart: r = CallFn(e.start, obj, 0, w); break;
        case kStop: r = CallFn(e.stop, obj, 0, w); break;
        case kClose: r = CallFn(e.close, obj, 0, w); break;
        case kIsPlaying: r = CallFn(e.isPlaying, obj, 0, w); break;
        case kAdvance: CallFn(e.advance, obj, 0, w), isVoid = true; break;
        case kPickNextKey:
            key = cGZPersistResourceKey{s.b, s.c, s.a, s.b ^ s.c};
            w[0] = P(&key), r = CallFn(e.pick, obj, 1, w);
            b.push_back(key.type), b.push_back(key.group), b.push_back(key.instance), b.push_back(key.resource);
            break;
        case kCreateTexture: {
            const char *const kOther = "otherName";
            const unsigned n = s.a % 4;
            w[0] = n == 3 ? 0 : n == 2 ? P(kOther) : P(ch.mName.mString.AsInterface()->ToChar());
            w[1] = s.b % 5 == 0 ? 0 : P(&gChnDecoders.fakes[s.b % kChnPool]);
            r = CallFn(e.createTexture, obj, 2, w);
            break;
        }
        case kReleaseTexture: CallFn(e.releaseTexture, obj, 0, w), isVoid = true; break;
        case kSound:
            out = nullptr;
            w[0] = P(&out), r = CallFn(e.sound, obj, 1, w);
            b.push_back(ChnId(out));
            break;
        case kOpenStream: {
            const uint32_t n = shows + commercials;
            if (n && s.a % 3) {
                const uint32_t k = s.b % n;
                const uint32_t at = k < shows ? 0x4c : 0x58;
                key = reinterpret_cast<const cGZPersistResourceKey *>(uintptr_t(Word(obj, at)))[k < shows ? k : k - shows];
            } else {
                key = cGZPersistResourceKey{kChnKeyType, s.b % 16, s.c % 64, s.a & 1};
            }
            out = nullptr;
            w[0] = P(&key), w[1] = P(&out), r = CallFn(e.openStream, obj, 2, w);
            b.push_back(ChnId(out));
            break;
        }
        case kRemoveKey: {
            const uint32_t n = shows + commercials;
            if (n && s.a % 4) {
                const uint32_t k = s.b % n;
                const uint32_t at = k < shows ? 0x4c : 0x58;
                key = reinterpret_cast<const cGZPersistResourceKey *>(uintptr_t(Word(obj, at)))[k < shows ? k : k - shows];
            } else {
                key = cGZPersistResourceKey{kChnKeyType, s.b % 16, s.c % 64, s.a & 1};
            }
            w[0] = P(&key), CallFn(e.removeKey, obj, 1, w), isVoid = true;
            break;
        }
        case kApplyEmitter: CallFn(e.applyEmitter, obj, 0, w), isVoid = true; break;
        case kSetSequential:
            w[0] = (s.b % 2 ? s.b & 0xffffff00u : 0) | (s.a % 3 == 0 ? 0 : s.a % 3 == 1 ? 1 : s.a & 0xff);
            CallFn(e.setSequential, obj, 1, w), isVoid = true;
            break;
        case kSetName: w[0] = P(names[s.a % 2].mString.AsInterface()), CallFn(e.setName, obj, 1, w), isVoid = true; break;
        case kFolded: {
            const unsigned k = s.a % 6;
            w[0] = s.b % 3 ? s.c : s.c & 0xff;
            r = CallFn(e.folded[k], obj, k < 4 ? 1 : 0, w);
            isVoid = k < 4;
            break;
        }
        case kConfigure: {
            // The settings reader's setters and PickNextKey's own words, written alike on both sides.
            ch.mKey = s.a;
            ch.mFileInstance = s.b % 4 ? s.b % 8 : s.b;
            const uint32_t g = s.c;
            ch.mShowGroup = g * 8 + (g >> 3) % 8, ch.mShowGroupAlt = s.b % 3 ? ch.mShowGroup ^ (s.a & 7) : ~ch.mShowGroup;
            // Sometimes the show folder's group (the two settings naming the same directory): keys in both lists.
            ch.mCommercialGroup = s.c % 5 == 0 ? ch.mShowGroup : (g >> 8) * 8 + (g >> 11) % 8;
            ch.mCommercialGroupAlt = s.a % 3 ? ch.mCommercialGroup ^ (s.c >> 5 & 7) : ~ch.mCommercialGroup;
            ch.mCommercialInterval = s.c >> 16;
            const int32_t states[] = {-1, 0, 1, 2};
            ch.mState = states[(s.a >> 4) % 4];
            ch.mShowIndex = (s.b >> 8) % 6;
            ch.mLastCommercial = (s.c >> 20) % 4;
            ch.mDontRestart = uint8_t(s.a >> 9 & 1);
            isVoid = true;
            break;
        }
        case kAddRef: r = vtfaces::CallSlot(obj, 1, 0, w), isBool = false; break;
        case kRelease: r = vtfaces::CallSlot(obj, 2, 0, w), isBool = false; break;
        case kQuery: {
            static uint32_t q;
            q = 0x5a5a5a5a;
            const uint32_t iids[] = {1, 0, 0x12345678, nTSSG::cIVideoTextureUpdateStrategy::kIid};
            w[0] = s.a % 5 ? iids[s.a % 4] : s.a, w[1] = P(&q);
            r = vtfaces::CallSlot(obj, 0, 2, w) & 0xff;
            b.push_back(ChnNorm(q));
            if (r && q == P(obj)) vtfaces::CallSlot(obj, 2, 0, w); // the count the answer took, given back
            break;
        }
        case kRemoveRef: r = vtfaces::CallSlot(obj, 4, 0, w), isBool = false; break;
        case kRefCount: r = vtfaces::CallSlot(obj, 5, 0, w), isBool = false; break;
        default: break;
        }
        b.push_back(isVoid ? 0 : isBool ? r & 0xff : ChnNorm(r));
        DumpObject(b, obj);
        DumpChannelFakes(b);
        if (!paths) continue;
        auto delta = [&](ChnEvent k) { return gChnCalls[k - kChnService] - before[k - kChnService]; };
        const bool yes = r & 0xff;
        switch (op) {
        case kPrepare: paths->Hit(hadPrepared ? pPrepareDone : yes ? pPrepareOk : pPrepareNoPersist); [[fallthrough]];
        case kBuildLists:
            if (delta(kChnKeys)) {
                paths->Hit(pBuildLists);
                if (gChnGroupKeys[ch.mShowGroupAlt & 7] || gChnGroupKeys[ch.mCommercialGroupAlt & 7]) paths->Hit(pBuildListsAlt);
            }
            break;
        case kAddReceiver:
            if (!delta(kChnRcvCreate)) paths->Hit(pAddKnown);
            else if (Word(obj, 0x90) == hadReceivers) paths->Hit(pAddRefused);
            else if (!ch.mMovie.Get()) paths->Hit(pAddNoMovie);
            else paths->Hit(yes ? pAddStarted : pAddStartRefused);
            break;
        case kHasReceiver: paths->Hit(yes ? pHas : pHasNot); break;
        case kRemoveReceiver: paths->Hit(!yes ? pRemoveUnknown : Word(obj, 0x90) ? pRemoveKept : pRemoveLast); break;
        case kStopReceivers: paths->Hit(pStopReceivers); break;
        case kOpen:
            if (yes) paths->Hit(pOpenPlayed);
            else if (!hadReceivers) paths->Hit(pOpenNoReceivers);
            else if (!ch.mPlayOnce && shows + commercials == 0) paths->Hit(pOpenNoKey);
            else if (!delta(kChnRead)) paths->Hit(pOpenNoStream);
            else if (!delta(kChnDecInit)) paths->Hit(pOpenNoDecoder);
            else if (!delta(kChnDecOpen)) paths->Hit(pOpenInitFailed);
            else if (!delta(kChnDecPlay)) paths->Hit(pOpenNoTexture);
            else paths->Hit(pOpenPlayRefused);
            if (delta(kChnEventId)) paths->Hit(pOpenCheatEvent);
            break;
        case kStart: paths->Hit(pStart); break;
        case kStop: paths->Hit(hadMovie || hadStream ? pStopPlaying : pStopIdle); break;
        case kClose: paths->Hit(pClose); break;
        case kAdvance: paths->Hit(hadTexture ? pAdvanceTexture : pAdvanceNone); break;
        case kPickNextKey:
            if (!yes) paths->Hit(pPickEmpty);
            else if (games) paths->Hit(pPickGames);
            else if (ch.mState == 2) paths->Hit(pPickShow);
            else paths->Hit(commercials == 1 ? pPickCommercialOne : pPickCommercialRandom);
            (void)hadState;
            break;
        case kCreateTexture:
            paths->Hit(yes ? pTexMade : !w[0] || !w[1] || !delta(kChnMatReset) && !gChnTexturesNull ? pTexNone : pTexFailed);
            break;
        case kSound: paths->Hit(yes ? pSoundGiven : pSoundNone); break;
        case kOpenStream:
            if (!delta(kChnFindSegment)) paths->Hit(pStreamNoPersist);
            else if (!delta(kChnSegQuery)) paths->Hit(pStreamNoSegment);
            else if (delta(kChnFilePath)) paths->Hit(pStreamFile);
            else if (!delta(kChnOpenRecord)) paths->Hit(pStreamFileNone);
            else paths->Hit(delta(kChnSetRecord) ? pStreamRecord : pStreamRecordNoWrapper);
            break;
        case kRemoveKey:
            if (ListSize(obj, 0x4c) < shows) {
                // The same key also in the commercial list (Folder and CommercialFolder the same directory): kept there.
                const auto *c = reinterpret_cast<const cGZPersistResourceKey *>(uintptr_t(Word(obj, 0x58)));
                bool both = false;
                for (uint32_t k = 0; k < ListSize(obj, 0x58); ++k) both |= !std::memcmp(&c[k], &key, sizeof key);
                paths->Hit(both ? pRemoveKeyBoth : pRemoveKeyShow);
            } else if (ListSize(obj, 0x58) < commercials) paths->Hit(pRemoveKeyCommercial);
            break;
        case kApplyEmitter: paths->Hit(hadEmitter ? pApplyEmitter : pApplyNone); break;
        case kFolded: paths->Hit(pFolded); break;
        case kAddRef: paths->Hit(pAddRef); break;
        case kRelease: paths->Hit(pRelease); break;
        case kQuery: paths->Hit(pQuery); break;
        case kRemoveRef: paths->Hit(pRemoveRef); break;
        case kRefCount: paths->Hit(pRefCount); break;
        default: break;
        }
    }
    // The end.
    uint32_t r = 0, w[1] = {end == 1 ? 1u : 0u};
    const int mark = deletes.Count();
    switch (end) {
    case 0:
        while (Word(obj, 4) > 1) b.push_back(vtfaces::CallSlot(obj, 2, 0, w));
        r = vtfaces::CallSlot(obj, 2, 0, w);
        break;
    case 1:
    case 2: r = ChnNorm(entries ? CallFn(e.deleting, obj, 1, w) : vtfaces::CallSlot(obj, 3, 1, w)); break;
    default: CallFn(e.dtor, obj, 0, w); break;
    }
    deletes.End();
    b.push_back(r);
    b.push_back(uint32_t(deletes.Count() - mark));
    bool freed = false;
    for (int i = mark; i < deletes.Count(); ++i) {
        const shape::DeleteRecorder::Call &c = deletes.At(i);
        uint32_t tag = 0x0c000000u;
        if (c.block == obj) tag = 0x0a000000u, freed = true;
        for (const ChnRegistry *reg : {&gChnReceivers, &gChnProxies, &gChnStrategies}) {
            const int k = reg->Find(c.block);
            if (k >= 0) tag = reg->tag | uint32_t(k) << 8;
        }
        b.push_back(tag), b.push_back(c.size);
    }
    if (!freed && end == 2) DumpObject(b, obj);
    DumpChannelFakes(b);
    deletes.Release();
    if (!freed) ::operator delete(obj);
    gChnObj = nullptr;
    *cell = nullptr;
    if (paths) paths->Hit(pEndRelease + end);
}

void Run(difftest::Context &ctx, bool entries, const Entries (&e)[2], const char *what)
{
    FakeAllocatorService allocator(ctx);
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::StandIn strategy{0x404f50u, const_cast<uint8_t *>(&cTextureUpdateStrategyVideo_Constructor), shape::CodeOf(&ChnStratMake)};
    shape::StandIn service{0x14323fu, &RZFramework, &ChnStandService};
    shape::StandIn director{0x1ae18du, &GZCOM, &ChnStandDirector};
    shape::StandIn singleton{0x20ddfbu, &TSGlobals, &ChnStandGlobals};
    shape::StandIn materials{0xae8900u, &GetCachedQueriedObject, &ChnStandMaterials};
    shape::StandIn textures{0xae8750u, &nGZSceneGraph::TextureManager, &ChnStandTextures};
    shape::StandIn random{0x1b8bc8u, &cRZRandom::Construct, &StandRandom};
    shape::CodePatch randomAt{shape::CodeOf(&cRZRandom::ConstructAt), shape::CodeOf(&StandRandomAt)};
    shape::StandIn rcvCreate{0x404310u, &ChnReceiver::CreateRenderer, &ChnRcvCreate};
    shape::StandIn rcvRelease{0x4043d0u, &ChnReceiver::ReleaseObjects, &ChnRcvRelease};
    shape::StandIn rcvStart{0x404400u, &ChnReceiver::Start, &ChnRcvStart};
    shape::StandIn rcvStop{0x404880u, &ChnReceiver::Stop, &ChnRcvStop};
    void **const cell = GameAddress<void *>(0x10faf6c);
    void *const savedCell = *cell;
    Paths<kPaths> paths{kPathNames};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed * 5 + 1);
        Step steps[48];
        const unsigned count = 8 + rng() % 40;
        static const Op kWeighted[] = {
            kPrepare, kPrepare, kPrepare, kBuildLists, kAddReceiver, kAddReceiver, kAddReceiver, kAddReceiver, kHasReceiver,
            kRemoveReceiver, kRemoveReceiver, kStopReceivers, kOpen, kOpen, kOpen, kStart, kStart, kStop, kStop, kClose,
            kIsPlaying, kAdvance, kPickNextKey, kPickNextKey, kPickNextKey, kCreateTexture, kCreateTexture, kReleaseTexture,
            kSound, kOpenStream, kOpenStream, kOpenStream, kRemoveKey, kRemoveKey, kApplyEmitter, kSetSequential, kSetName,
            kFolded, kConfigure, kAddRef, kRelease, kQuery, kRemoveRef, kRefCount};
        for (unsigned i = 0; i < count; ++i) {
            Step &s = steps[i];
            s.op = i == 0 ? kAddRef : i == 1 ? kConfigure : i == 2 && rng() % 4 ? kPrepare : kWeighted[rng() % std::size(kWeighted)];
            s.a = rng(), s.b = rng(), s.c = rng();
        }
        const unsigned end = rng() % (entries ? 4 : 3);
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            out[side].reserve(1u << 18);
            RunSide(out[side], entries, e[side], steps, count, end, seed, cell, side == 0 ? &paths : nullptr);
        }
        if (!Same(ctx, out[0], out[1], what, seed)) {
            // Where: the last step marker before the first difference (a marker-shaped word can mislead; a guide only).
            size_t i = 0, mark = 0;
            while (i < out[0].size() && i < out[1].size() && out[0][i] == out[1][i]) ++i;
            for (size_t j = 0; j < i; ++j)
                if ((out[0][j] & 0xffffff00u) == 0x5300u) mark = j;
            ctx.Fail("%s seed %u: after the step marker at word %u (op %u), %u words on", what, seed, unsigned(mark),
                     unsigned(out[0][mark] & 0xff), unsigned(i - mark));
            break;
        }
    }
    *cell = savedCell;
    const uint64_t skip = entries ? (1ull << pAddRef | 1ull << pRelease | 1ull << pQuery | 1ull << pRemoveRef |
                                     1ull << pRefCount)
                                  : 1ull << pEndDestruct;
    paths.Check(ctx, what, skip);
}

Entries Image(difftest::Context &ctx)
{
    Entries e;
    auto o = [&](uint32_t rva) { return ctx.Original<void *>(rva); };
    e.ctor = o(0x3bc860), e.dtor = o(0x3bc9c0), e.deleting = o(0x3bcb10), e.addReceiver = o(0x3bcb40);
    e.pick = o(0x3bcd60), e.createTexture = o(0x3bcfa0), e.releaseTexture = o(0x3bd1a0), e.sound = o(0x3bd200);
    e.openStream = o(0x3bd2b0), e.hasReceiver = o(0x3bd5d0), e.prepare = o(0x3bd610), e.buildLists = o(0x3bd720);
    e.isPlaying = o(0x3bd8d0), e.removeKey = o(0x3bd920), e.removeReceiver = o(0x3bd9d0), e.start = o(0x3bdad0);
    e.setSequential = o(0x3bdbf0), e.setName = o(0x3bdc00), e.applyEmitter = o(0x3bdc10), e.close = o(0x3bdc90);
    e.open = o(0x3bdcc0), e.stop = o(0x3bdf70), e.stopReceivers = o(0x3be060), e.advance = o(0x3be0f0);
    const uint32_t folded[6] = {0x3bdbc0, 0x3bdbd0, 0x3bdbe0, 0x3bdc80, 0x3bd8f0, 0x3bd900};
    for (unsigned i = 0; i < 6; ++i) e.folded[i] = o(folded[i]);
    return e;
}
Entries Ours(bool entries)
{
    using A = nTSSG::cVideoBroadcastChannelAdapters;
    Entries e;
    e.ctor = Code(&A::Construct), e.dtor = Code(&A::Destruct), e.deleting = Code(&A::DeletingDestructor);
    if (entries) {
        e.addReceiver = Code(&A::AddReceiver), e.pick = Code(&A::PickNextKey), e.createTexture = Code(&A::CreateTexture);
        e.releaseTexture = Code(&A::ReleaseTexture), e.sound = Code(&A::SoundOfFirstReceiver);
        e.openStream = Code(&A::OpenStream), e.hasReceiver = Code(&A::HasReceiver), e.prepare = Code(&A::Prepare);
        e.buildLists = Code(&A::BuildLists), e.isPlaying = Code(&A::IsPlaying), e.removeKey = Code(&A::RemoveKey);
        e.removeReceiver = Code(&A::RemoveReceiver), e.start = Code(&A::Start), e.setSequential = Code(&A::SetSequential);
        e.setName = Code(&A::SetName), e.applyEmitter = Code(&A::ApplyEmitter), e.close = Code(&A::Close);
        e.open = Code(&A::Open), e.stop = Code(&A::Stop), e.stopReceivers = Code(&A::StopReceivers);
        e.advance = Code(&A::Advance);
    } else {
        e.addReceiver = Code(&OurAddReceiver), e.pick = Code(&OurPick), e.createTexture = Code(&OurCreateTexture);
        e.releaseTexture = Code(&OurReleaseTexture), e.sound = Code(&OurSound), e.openStream = Code(&OurOpenStream);
        e.hasReceiver = Code(&OurHasReceiver), e.prepare = Code(&OurPrepare), e.buildLists = Code(&OurBuildLists);
        e.isPlaying = Code(&OurIsPlaying), e.removeKey = Code(&OurRemoveKey), e.removeReceiver = Code(&OurRemoveReceiver);
        e.start = Code(&OurStart), e.setSequential = Code(&OurSetSequential), e.setName = Code(&OurSetName);
        e.applyEmitter = Code(&OurApplyEmitter), e.close = Code(&OurClose), e.open = Code(&OurOpen);
        e.stop = Code(&OurStop), e.stopReceivers = Code(&OurStopReceivers), e.advance = Code(&OurAdvance);
    }
    e.folded[0] = Code(&OurSetInterval), e.folded[1] = Code(&OurSetCommercial), e.folded[2] = Code(&OurSetDontRestart);
    e.folded[3] = Code(&OurSetFile), e.folded[4] = Code(&OurHasEnded), e.folded[5] = Code(&OurIsStopping);
    return e;
}

DIFF_TEST(VideoBroadcastChannel_Slots, 0x3bc860)
{
    const Entries e[2] = {Image(ctx), Ours(false)};
    Run(ctx, false, e, "video broadcast channel slots");
}

DIFF_TEST(VideoBroadcastChannel_Entries, 0x3bc860)
{
    const Entries e[2] = {Image(ctx), Ours(true)};
    Run(ctx, true, e, "video broadcast channel entries");
}

const vtpair::Entry kVideoStrategyVtPairs[] = {
    {"nTSSG::cTextureUpdateStrategyVideo", 0xdc23e8,
     []() -> const void * {
         static nTSSG::cTextureUpdateStrategyVideo probe;
         const void *vt = nullptr;
         std::memcpy(&vt, &probe, sizeof(vt));
         return vt;
     }},
    {"nTSSG::cTextureUpdateStrategyVideo::cIVideoTextureUpdateStrategy", 0xdc2408,
     []() -> const void * {
         static nTSSG::cTextureUpdateStrategyVideo probe;
         const void *vt = nullptr;
         std::memcpy(&vt, reinterpret_cast<const uint8_t *>(&probe) + 8, sizeof(vt));
         return vt;
     }},
};
REGISTER_VT_PAIRS(kVideoStrategyVtPairs);

DIFF_TEST(TextureUpdateStrategyVideo_Ctor, 0x404f50)
{
    using Strategy = nTSSG::cTextureUpdateStrategyVideo;
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x404f50);
    auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0x404fd0);

    std::mt19937 rng(0x404f50);
    for (int i = 0; i < 64; ++i) {
        alignas(Strategy) uint8_t bufA[Strategy::kSize];
        alignas(Strategy) uint8_t bufB[Strategy::kSize];
        for (size_t k = 0; k < Strategy::kSize; ++k) {
            const uint8_t byte = static_cast<uint8_t>(rng());
            bufA[k] = byte;
            bufB[k] = byte;
        }
        void *const retA = origCtor(bufA);
        Strategy *const retB = nTSSG::cTextureUpdateStrategyVideoAdapters::Construct(bufB, nullptr);
        ++ctx.cases;
        if (retA != bufA || static_cast<void *>(retB) != bufB) {
            ctx.Fail("ctor return pointer mismatch at trial %d", i);
            break;
        }
        const auto *const wordsA = reinterpret_cast<const uint32_t *>(bufA);
        const auto *const wordsB = reinterpret_cast<const uint32_t *>(bufB);
        if (!vtpair::Same(wordsA[0], wordsB[0]) || !vtpair::Same(wordsA[2], wordsB[2]) ||
            !vtpair::Same(wordsA[3], wordsB[3])) {
            ctx.Fail("ctor vtable pair mismatch at trial %d: (%08x,%08x) (%08x,%08x) (%08x,%08x)", i, wordsA[0],
                     wordsB[0], wordsA[2], wordsB[2], wordsA[3], wordsB[3]);
            origDtor(bufA);
            retB->~Strategy();
            break;
        }
        auto *const objA = reinterpret_cast<Strategy *>(bufA);
        if (objA->mRefs != retB->mRefs || objA->mRefs != 0 ||
            objA->mName.mString != retB->mName.mString || !retB->mName.mString.empty() ||
            objA->mName.mRefCount != retB->mName.mRefCount ||
            objA->mDecoder.Get() != retB->mDecoder.Get() || retB->mDecoder.Get() != nullptr ||
            objA->mUnidentified30 != retB->mUnidentified30) {
            ctx.Fail("ctor state mismatch at trial %d", i);
            origDtor(bufA);
            retB->~Strategy();
            break;
        }
        origDtor(bufA);
        retB->~Strategy();
    }
}

namespace strattest {

struct LogEntry {
    uint32_t tag;
    uint32_t a;
    uint32_t b;
    uint32_t c;
    bool operator==(const LogEntry &o) const { return tag == o.tag && a == o.a && b == o.b && c == o.c; }
};

struct DecoderFake : nTSSG::cIGZVideoDecoder {
    uint32_t id = 0;
    uint32_t refs = 0;
    std::vector<LogEntry> *log = nullptr;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        ++refs;
        if (log) log->push_back({1, id, refs, 0});
        return refs;
    }
    uint32_t Release() override
    {
        --refs;
        if (log) log->push_back({2, id, refs, 0});
        return refs;
    }
    bool Init() override { return false; }
    bool Shutdown() override { return false; }
    void Open(cIGZFile *, uint32_t) override {}
    bool SetSound(cIGZSnd *) override { return false; }
    bool Play() override { return false; }
    bool Stop() override { return false; }
    bool IsPlaying() override { return false; }
    void SetSoundEnabled(bool) override {}
    void SetDisplaySize(uint32_t, uint32_t) override {}
    bool GetSize(uint32_t *, uint32_t *) override { return false; }
    bool SetFrameRate(uint32_t) override { return false; }
    bool GetFrame(cIGZBuffer **) override { return false; }
    void UnidentifiedSlot17(uint32_t, uint32_t, uint32_t) override {}
    bool DrawFrame(cIGZBuffer *buf) override
    {
        const uint32_t locked = buf ? static_cast<uint32_t>(buf->IsLocked()) : 0u;
        const uint32_t w = buf ? buf->GetWidth() : 0u;
        const uint32_t h = buf ? buf->GetHeight() : 0u;
        if (log) log->push_back({3, id, locked, (w << 16) | (h & 0xffffu)});
        return buf != nullptr;
    }
};

struct SurfaceFake {
    void *const *vtable = nullptr;
    uint32_t refs = 0;
    bool failLock = false;
    bool holdSurface = true;
    bool unlockReleases = false;
    uint32_t width = 4;
    uint32_t height = 2;
    uint32_t pitch = 16;
    uint32_t rowBytes = 12;
    uint8_t pixels[128]{};
    std::vector<LogEntry> *log = nullptr;
};

uint32_t __fastcall SurfAddRef(SurfaceFake *s, void *)
{
    ++s->refs;
    if (s->log) s->log->push_back({10, s->refs, 0, 0});
    return s->refs;
}
uint32_t __fastcall SurfRelease(SurfaceFake *s, void *)
{
    --s->refs;
    if (s->log) s->log->push_back({11, s->refs, 0, 0});
    return s->refs;
}
uint32_t __fastcall SurfLock(SurfaceFake *s, void *, nGZGraphic4::cSurfaceLock *lock, bool readOnly)
{
    if (s->log) s->log->push_back({12, readOnly ? 1u : 0u, s->failLock ? 0u : 1u, 0});
    if (s->failLock) return 0;
    if (s->holdSurface) {
        ++s->refs;
        lock->surface = reinterpret_cast<nGZGraphic4::cILockableSurface *>(s);
    } else {
        lock->surface = nullptr;
    }
    lock->rect = {0, 0, static_cast<int32_t>(s->width), static_cast<int32_t>(s->height)};
    lock->bits = s->pixels;
    lock->pitch = static_cast<int32_t>(s->pitch);
    lock->rowBytes = s->rowBytes;
    lock->rows = s->height;
    return s->pitch;
}
uint32_t __fastcall SurfUnlock(SurfaceFake *s, void *, nGZGraphic4::cSurfaceLock *lock)
{
    if (s->log) s->log->push_back({13, lock->surface ? 1u : 0u, s->unlockReleases ? 1u : 0u, 0});
    if (s->unlockReleases && lock->surface == reinterpret_cast<nGZGraphic4::cILockableSurface *>(s)) {
        --s->refs;
        lock->surface = nullptr;
    }
    return 0;
}
void *const kSurfaceVtable[29] = {
    nullptr,
    reinterpret_cast<void *>(&SurfAddRef),
    reinterpret_cast<void *>(&SurfRelease),
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr,
    reinterpret_cast<void *>(&SurfLock),
    reinterpret_cast<void *>(&SurfUnlock),
    nullptr,
};

struct SideResult {
    std::vector<LogEntry> log;
    uint32_t decARefs = 0;
    uint32_t decBRefs = 0;
    uint32_t surfRefs = 0;
    uint8_t pixels[128]{};
    uint32_t heapBlocks = 0;
    uint32_t heapBytes = 0;
};

SideResult RunStrategyLife(difftest::Context &ctx, bool original, uint32_t seed)
{
    using Strategy = nTSSG::cTextureUpdateStrategyVideo;
    SideResult res{};
    res.log.reserve(256);
    DecoderFake decA{};
    decA.id = 1;
    decA.log = &res.log;
    DecoderFake decB{};
    decB.id = 2;
    decB.log = &res.log;
    SurfaceFake surf{};
    surf.vtable = kSurfaceVtable;
    surf.log = &res.log;

    std::mt19937 rng(seed);
    for (uint8_t &b : surf.pixels) b = static_cast<uint8_t>(rng());

    difftest::AllocationCounter counter;
    void *raw = nullptr;
    if (original) {
        raw = ctx.Original<void *(__thiscall *)(void *)>(0x404f50)(::operator new(Strategy::kSize));
    } else {
        raw = new Strategy;
    }
    auto *const primary = static_cast<nRZSceneGraph::cITextureUpdateStrategy *>(raw);
    auto *const strat = static_cast<Strategy *>(raw);
    auto *const video = reinterpret_cast<nTSSG::cIVideoTextureUpdateStrategy *>(
        reinterpret_cast<uint8_t *>(raw) + 8);
    primary->AddRef();

    // Optionally assign a long or short mName to exercise destructor heap string free.
    if (rng() % 2 == 0) {
        strat->mName.mString.assign("a_long_video_texture_strategy_name_exceeding_sso");
    } else if (rng() % 2 == 0) {
        strat->mName.mString.assign("short");
    }

    const unsigned ops = 8 + (rng() % 12);
    for (unsigned step = 0; step < ops; ++step) {
        const unsigned op = rng() % 5;
        if (op == 0) {
            // QueryInterface on +0 face and +8 face (adjustor thunk 0x4050df).
            static constexpr uint32_t kIids[] = {
                1u, nTSSG::cIVideoTextureUpdateStrategy::kIid, 0u, 0xdeadbeefu};
            const uint32_t iid = kIids[rng() % 4];
            const bool viaSecondary = (rng() % 2) != 0;
            const bool passNull = (rng() % 5) == 0;
            void *out = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5au));
            const bool ok = viaSecondary
                ? video->QueryInterface(iid, passNull ? nullptr : &out)
                : primary->QueryInterface(iid, passNull ? nullptr : &out);
            uint32_t outTag = 0;
            if (out == reinterpret_cast<void *>(uintptr_t(0x5a5a5a5au))) outTag = 0xffu;
            else if (out == raw) outTag = 1u;
            else if (out == static_cast<void *>(video)) outTag = 2u;
            else outTag = 0xeeu;
            res.log.push_back({20, iid, static_cast<uint32_t>(ok), (viaSecondary ? 0x100u : 0u) | outTag});
            if (ok) {
                static_cast<cIGZUnknown *>(out)->Release();
            }
            res.log.push_back({21, strat->mRefs, 0, 0});
        } else if (op == 1 || op == 2) {
            // SetDecoder (0x405100) via +8 face: null, decA, or decB.
            const unsigned pick = rng() % 3;
            nTSSG::cIGZVideoDecoder *const target = pick == 0 ? nullptr : (pick == 1 ? &decA : &decB);
            video->SetDecoder(target);
            const uint32_t heldTag = strat->mDecoder.Get() == nullptr ? 0u
                : (strat->mDecoder.Get() == &decA ? 1u : (strat->mDecoder.Get() == &decB ? 2u : 0xeeu));
            res.log.push_back({22, pick, heldTag, 0});
        } else {
            // Update (0x405130) via +0 face: both null-decoder white fill and decoder DrawFrame paths.
            surf.failLock = (rng() % 3) == 0;
            surf.holdSurface = (rng() % 4) != 0;
            surf.unlockReleases = (rng() % 3) == 0;
            surf.width = 1 + (rng() % 4);
            surf.height = 1 + (rng() % 4);
            surf.pitch = 16;
            surf.rowBytes = 4 * surf.width;
            for (uint8_t &b : surf.pixels) b = static_cast<uint8_t>(rng());
            primary->Update(reinterpret_cast<nGZGraphic4::cILockableSurface *>(&surf), rng() % 6, (rng() % 2) != 0);
            uint32_t hash = 2166136261u;
            for (uint8_t b : surf.pixels) hash = (hash ^ b) * 16777619u;
            res.log.push_back({23, hash, surf.refs, 0});
        }
    }

    // Final Release -> deleting destructor (0x405080, flags=1) -> ~cTextureUpdateStrategyVideo (0x404fd0).
    const uint32_t rem = primary->Release();
    res.log.push_back({24, rem, 0, 0});
    counter.Stop();

    res.decARefs = decA.refs;
    res.decBRefs = decB.refs;
    res.surfRefs = surf.refs;
    std::memcpy(res.pixels, surf.pixels, sizeof(res.pixels));
    res.heapBlocks = static_cast<uint32_t>(counter.Blocks());
    res.heapBytes = static_cast<uint32_t>(counter.Bytes());
    return res;
}

} // namespace strattest

// Verifies all 5 virtual methods of nTSSG::cTextureUpdateStrategyVideo:
//   0x4050a0 QueryInterface (+ 0x4050df +8 adjustor thunk)
//   0x405100 SetDecoder (shared_vf_405100)
//   0x405130 Update (decoder DrawFrame path + null-decoder cTextureUpdateStrategy::Update fallback)
//   0x404fd0 ~cTextureUpdateStrategyVideo
//   0x405080 DeletingDestructor (slot 6: flags=1 via Release and flags=0 direct)
DIFF_TEST(TextureUpdateStrategyVideo_Methods, 0x4050a0)
{
    for (uint32_t seed = 1; seed <= 128; ++seed) {
        const strattest::SideResult a = strattest::RunStrategyLife(ctx, true, seed);
        const strattest::SideResult b = strattest::RunStrategyLife(ctx, false, seed);
        ++ctx.cases;
        if (a.log != b.log || a.decARefs != b.decARefs || a.decBRefs != b.decBRefs ||
            a.surfRefs != b.surfRefs || std::memcmp(a.pixels, b.pixels, sizeof(a.pixels)) != 0 ||
            a.heapBlocks != b.heapBlocks || a.heapBytes != b.heapBytes || b.heapBlocks != 0) {
            ctx.Fail("TextureUpdateStrategyVideo_Methods mismatch at seed %u (log %zu vs %zu, heap %u/%u vs %u/%u)",
                     seed, a.log.size(), b.log.size(), a.heapBlocks, a.heapBytes, b.heapBlocks, b.heapBytes);
            return;
        }
    }

    // Also test deleting destructor slot 6 with flags=0 on stack storage (no free, returns this).
    using Strategy = nTSSG::cTextureUpdateStrategyVideo;
    for (int withDec = 0; withDec < 2; ++withDec) {
        alignas(Strategy) uint8_t bufA[Strategy::kSize]{};
        alignas(Strategy) uint8_t bufB[Strategy::kSize]{};
        std::vector<strattest::LogEntry> logA, logB;
        strattest::DecoderFake decA{}, decB{};
        decA.id = decB.id = 1;
        decA.log = &logA;
        decB.log = &logB;

        ctx.Original<void *(__thiscall *)(void *)>(0x404f50)(bufA);
        ::new (bufB) Strategy;
        auto *const vidA = reinterpret_cast<nTSSG::cIVideoTextureUpdateStrategy *>(bufA + 8);
        auto *const vidB = reinterpret_cast<nTSSG::cIVideoTextureUpdateStrategy *>(bufB + 8);
        if (withDec) {
            vidA->SetDecoder(&decA);
            vidB->SetDecoder(&decB);
        }
        reinterpret_cast<Strategy *>(bufA)->mName.mString.assign("stack_long_name_exceeding_sso_buffer");
        reinterpret_cast<Strategy *>(bufB)->mName.mString.assign("stack_long_name_exceeding_sso_buffer");

        using DelDtorFn = void *(__thiscall *)(void *, uint32_t);
        void *const *vtA = nullptr;
        void *const *vtB = nullptr;
        std::memcpy(&vtA, bufA, sizeof(vtA));
        std::memcpy(&vtB, bufB, sizeof(vtB));
        void *const retA = reinterpret_cast<DelDtorFn>(vtA[6])(bufA, 0u);
        void *const retB = reinterpret_cast<DelDtorFn>(vtB[6])(bufB, 0u);
        ++ctx.cases;
        if (retA != bufA || retB != bufB || logA != logB || decA.refs != decB.refs || decB.refs != 0) {
            ctx.Fail("DeletingDestructor flags=0 mismatch (withDec=%d)", withDec);
            return;
        }
    }
}

} // namespace
