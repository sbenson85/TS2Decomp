// nTSSG::cVideoBroadcastSoundEmitterProxy (lane 261123i): two scripted tests on an object each side builds itself
// (the original side with the image's constructor 0x404a00, ours with the hook row's entry).
//   - VideoBroadcastProxy_Slots: every slot of the three tables (38 + 5 + 4) called through the object's own vtables:
//     the image's tables, thunks and bodies on the original side (Release's deleting call goes through the image's
//     slot 37), our compiler's tables, adjustor thunks and overrides on ours.
//   - VideoBroadcastProxy_Entries: the thirteen hooked RVAs called directly (ctx.Original) against the hook rows'
//     entry points, `this` where each body takes it (the object, the holder face +4, the elapsed-time face +8).
// Per trial a script (the same on both sides): an AddRef (the count 0 to 1), then drawn calls: AddRef and Release
// (while the count stays above 1) through any face, QueryInterface (1, the three iids, others) through any face,
// cIGZSnd's slots 3-36 with drawn words, the holder's set (a fake source, the same one again, or none) and get, the
// elapsed time, and SetTarget 0x404e30 (non-virtual: its entry on both tests; a fake sound, the one held, or none;
// lane 261124e). The fakes (tests/sg_video_broadcast_fx.h) log every call with the proxy's lock count. Then the
// end: Releases down to deletion, slot 37 with flag 1 (freed) or 0 (kept), or (entries) the destructor alone.
// Compared after each call: the answer (al for the bools; none for the void slots 13 and 32: not a narrowing, there is
// no output), the out words, the object's words (our tables recorded as the image's), the lock's table and count, the
// fakes' counts and calls; at the end the deletes (the object, the lock's block; their sizes) and the object when kept.
#include "sg_video_broadcast_fx.h"

namespace {

using namespace vbfx;

// cIGZSnd's slots: the stack words each takes, and what it answers ('b' a bool, 'd' a word, 'v' nothing).
constexpr uint8_t kPrimaryArgs[38] = {2, 0, 0, 0, 0, 4, 3, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0,
                                      0, 0, 1, 4, 0, 0, 1, 0, 1, 0, 2, 2, 0, 1, 1, 1, 3, 2, 1};
constexpr char kPrimaryKind[38 + 1] = "bdd" "bbbbbbbb" "dd" "v" "bbbbbb" "d" "bbb" "d" "b" "d" "b" "d" "bb" "d" "v" "bbbb" "d";
static_assert(sizeof kPrimaryKind == 39);

enum Op : uint8_t { kAddRef, kRelease, kQuery, kSlot, kSetSource, kGetSource, kElapsed, kSetTarget, kOps };
enum PathId : unsigned {
    pAddRef, pRelease, pQueryHit, pQueryMiss, pHolderFace, pElapsedFace, pFolded, pShutdownTarget, pShutdownSource,
    pPlayingTarget, pPlayingNone, pVolume, pPan, pElapsedAnswer, pElapsedNoFace, pElapsedNoTarget, pSourceNew,
    pSourceSame, pSourceNone, pGetSource, pTargetNew, pTargetSwap, pTargetSame, pTargetNone, pTargetNoneEmpty,
    pEndRelease, pEndFreed, pEndKept, pEndDestruct, kPaths
};
const char *const kPathNames[kPaths] = {
    "AddRef", "Release (kept)", "QueryInterface (a face)", "QueryInterface (none)", "through the holder face",
    "through the elapsed face", "a folded slot", "Shutdown (target)", "Shutdown (source)", "IsPlaying (target)",
    "IsPlaying (none)", "GetVolume", "GetPan", "GetElapsedTime (answered)", "GetElapsedTime (no face)",
    "GetElapsedTime (no target)", "SetDataSource (another)", "SetDataSource (the same)", "SetDataSource (none)",
    "GetDataSource", "SetTarget (into none)", "SetTarget (another)", "SetTarget (the same)", "SetTarget (none)",
    "SetTarget (none into none)", "deleted by Release", "slot 37 (1)", "slot 37 (0)", "destructor"};

struct Step {
    Op op;
    uint32_t face; // 0 the object, 1 the holder face, 2 the elapsed face
    uint32_t a[4];
};

uint32_t gOut[2];

void OnDelete(void *block) { Ev(kEvDelete, block == gObj ? 0xb0 : 0xc0); }

// The hooked RVAs and our entries.
struct Entries {
    void *ctor, *dtor, *deleting, *query, *addRef, *release, *shutdown, *playing, *volume, *pan, *setSource, *getSource,
        *elapsed, *setTarget;
};

template <typename T> void *Code(T fn) { return reinterpret_cast<void *>(fn); }

void RunSide(Blob &b, bool entries, const Entries &e, const Step *steps, unsigned count, unsigned end, uint32_t seed,
             Paths<kPaths> *paths)
{
    using A = nTSSG::cVideoBroadcastSoundEmitterProxyAdapters;
    (void)A::Construct;
    std::mt19937 draw(seed * 3 + 2), fill(seed * 7 + 5);
    StartSide(draw);
    shape::DeleteRecorder deletes;
    deletes.Hook(&OnDelete);
    auto *const obj = static_cast<uint8_t *>(::operator new(Proxy::kSize));
    for (uint32_t at = 0; at < Proxy::kSize; at += 4) *reinterpret_cast<uint32_t *>(obj + at) = fill() % 2 ? 0 : fill();
    gObj = obj;
    CallFn(e.ctor, obj, 0, nullptr);
    gLockReadable = true;
    DumpObject(b, obj);
    uint8_t *const faces[3] = {obj, obj + 4, obj + 8};
    for (unsigned i = 0; i < count; ++i) {
        const Step &s = steps[i];
        const uint32_t *const a = s.a;
        Op op = s.op;
        if (op == kRelease && Word(obj, 0xc) < 2) op = kAddRef;
        // The holder's slots through the holder face, the elapsed time through its face; cIGZUnknown's through any
        // (tables) or the object (entries).
        const bool unknown = op == kAddRef || op == kRelease || op == kQuery;
        uint8_t *const face = op == kSetSource || op == kGetSource ? faces[1]
                              : op == kElapsed                     ? faces[2]
                              : unknown && !entries                ? faces[s.face]
                                                                   : obj;
        gOut[0] = gOut[1] = 0x5a5a5a5a;
        const bool hadTarget = Word(obj, 0x10) != 0, hadSource = Word(obj, 0x14) != 0;
        const uint32_t oldSource = Word(obj, 0x14), oldTarget = Word(obj, 0x10);
        b.push_back(0x5300u | op);
        uint32_t r = 0, w[4] = {};
        char kind = 'd';
        unsigned slot = 0;
        switch (op) {
        case kAddRef: r = entries ? CallFn(e.addRef, obj, 0, w) : vtfaces::CallSlot(face, 1, 0, w); break;
        case kRelease: r = entries ? CallFn(e.release, obj, 0, w) : vtfaces::CallSlot(face, 2, 0, w); break;
        case kQuery:
            w[0] = a[0], w[1] = P(gOut);
            r = entries ? CallFn(e.query, obj, 2, w) : vtfaces::CallSlot(face, 0, 2, w);
            kind = 'b';
            break;
        case kSlot: {
            // Entries: the four bodies of their own (4 Shutdown, 7 IsPlaying, 20 GetVolume, 24 GetPan).
            static const uint8_t own[4] = {4, 7, 20, 24};
            // Tables: one in two of the four, else any of 3-36.
            slot = entries || a[3] % 2 ? own[a[0] % 4] : 3 + a[0] % 34;
            for (unsigned k = 0; k < 4; ++k) w[k] = a[k + 1 < 4 ? k + 1 : 0];
            if (slot == 34) w[0] = P(gOut);
            kind = kPrimaryKind[slot];
            if (entries) {
                void *const fn = slot == 4 ? e.shutdown : slot == 7 ? e.playing : slot == 20 ? e.volume : e.pan;
                r = CallFn(fn, obj, 0, w);
            } else {
                r = vtfaces::CallSlot(obj, slot, kPrimaryArgs[slot], w);
            }
            break;
        }
        case kSetSource:
            w[0] = a[0] % 4 == 3 ? 0 : P(static_cast<cIGZUnknown *>(&gSources[a[0] % 4])), w[1] = a[1];
            r = entries ? CallFn(e.setSource, face, 2, w) : vtfaces::CallSlot(face, 3, 2, w);
            kind = 'b';
            break;
        case kGetSource: r = entries ? CallFn(e.getSource, face, 0, w) : vtfaces::CallSlot(face, 4, 0, w); break;
        case kElapsed:
            w[0] = P(gOut);
            r = entries ? CallFn(e.elapsed, face, 1, w) : vtfaces::CallSlot(face, 3, 1, w);
            kind = 'b';
            break;
        case kSetTarget:
            // SetTarget 0x404e30 (lane 261124e): a fake sound, the one already held, or none; non-virtual, so both
            // tests call the entries (the image's body, our hook row's).
            w[0] = a[0] % 4 == 3 ? 0 : a[0] % 4 == 2 ? Word(obj, 0x10)
                                                     : P(static_cast<cIGZSnd *>(&gSounds[a[1] % kFakes]));
            CallFn(e.setTarget, obj, 1, w);
            kind = 'v';
            break;
        default: break;
        }
        b.push_back(slot);
        b.push_back(kind == 'b' ? r & 0xff : kind == 'v' ? 0 : Norm(r));
        b.push_back(Norm(gOut[0])), b.push_back(gOut[1]);
        DumpObject(b, obj);
        DumpFakes(b);
        if (paths) {
            switch (op) {
            case kAddRef: paths->Hit(pAddRef); break;
            case kRelease: paths->Hit(pRelease); break;
            case kQuery: paths->Hit((r & 0xff) ? pQueryHit : pQueryMiss); break;
            case kSlot:
                if (slot == 4) {
                    if (hadTarget) paths->Hit(pShutdownTarget);
                    if (hadSource) paths->Hit(pShutdownSource);
                } else if (slot == 7) paths->Hit(hadTarget ? pPlayingTarget : pPlayingNone);
                else if (slot == 20) paths->Hit(pVolume);
                else if (slot == 24) paths->Hit(pPan);
                else paths->Hit(pFolded);
                break;
            case kSetSource:
                paths->Hit(w[0] == 0 ? pSourceNone : w[0] == oldSource ? pSourceSame : pSourceNew);
                break;
            case kGetSource: paths->Hit(pGetSource); break;
            case kSetTarget:
                paths->Hit(w[0] == 0 ? (oldTarget ? pTargetNone : pTargetNoneEmpty)
                           : w[0] == oldTarget ? pTargetSame : oldTarget ? pTargetSwap : pTargetNew);
                break;
            case kElapsed: {
                const uint32_t t = Word(obj, 0x10);
                const FakeSound *fake = nullptr;
                for (unsigned k = 0; k < kFakes; ++k)
                    if (t == P(static_cast<cIGZSnd *>(&gSounds[k]))) fake = &gSounds[k];
                paths->Hit(!fake ? pElapsedNoTarget : fake->hasElapsed ? pElapsedAnswer : pElapsedNoFace);
                break;
            }
            default: break;
            }
            if (!entries && unknown && s.face == 1) paths->Hit(pHolderFace);
            if (!entries && unknown && s.face == 2) paths->Hit(pElapsedFace);
        }
    }
    // The end, the delete window around it alone (the blob is reserved: nothing of the test's is freed in it).
    gLockReadable = false;
    uint32_t r = 0, w[1] = {end == 1 ? 1u : 0u};
    deletes.Begin();
    switch (end) {
    case 0:
        while (Word(obj, 0xc) > 1) b.push_back(entries ? CallFn(e.release, obj, 0, w) : vtfaces::CallSlot(obj, 2, 0, w));
        r = entries ? CallFn(e.release, obj, 0, w) : vtfaces::CallSlot(obj, 2, 0, w);
        break;
    case 1:
    case 2: r = Norm(entries ? CallFn(e.deleting, obj, 1, w) : vtfaces::CallSlot(obj, 37, 1, w)); break;
    default: CallFn(e.dtor, obj, 0, w); break;
    }
    deletes.End();
    b.push_back(r);
    DumpDeletes(b, deletes, obj);
    const bool freed = deletes.Deleted(obj);
    if (!freed) DumpObject(b, obj); // the lock's block (freed by its destructor) is still kept by the recorder
    DumpFakes(b);
    deletes.Release();
    if (!freed) ::operator delete(obj);
    gObj = nullptr;
    if (paths) paths->Hit(pEndRelease + end);
}

void Run(difftest::Context &ctx, bool entries, const Entries (&e)[2], const char *what)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    Paths<kPaths> paths{kPathNames};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed * 5 + 1);
        Step steps[48];
        const unsigned count = 8 + rng() % 40;
        for (unsigned i = 0; i < count; ++i) {
            Step &s = steps[i];
            s.op = i == 0 ? kAddRef : Op(rng() % kOps);
            s.face = rng() % 3;
            for (uint32_t &x : s.a) x = rng();
            if (s.op == kQuery) {
                const uint32_t iids[] = {1, cIGZSnd::kIid, cIGZSndDataSourceHolder::kIid, cIGZSndGetElapsedTime::kIid, 0,
                                         cIGZSnd::kIid ^ 1};
                s.a[0] = rng() % 6 ? iids[rng() % std::size(iids)] : rng();
            }
        }
        const unsigned end = rng() % (entries ? 4 : 3);
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            out[side].reserve(1u << 16);
            RunSide(out[side], entries, e[side], steps, count, end, seed, side == 0 ? &paths : nullptr);
        }
        if (!Same(ctx, out[0], out[1], what, seed)) return;
    }
    const uint64_t skip = entries ? (1ull << pHolderFace | 1ull << pElapsedFace | 1ull << pFolded) : 1ull << pEndDestruct;
    paths.Check(ctx, what, skip);
}

Entries Image(difftest::Context &ctx)
{
    Entries e;
    e.ctor = ctx.Original<void *>(0x404a00), e.dtor = ctx.Original<void *>(0x404a80);
    e.deleting = ctx.Original<void *>(0x404b00), e.query = ctx.Original<void *>(0x404ce0);
    e.addRef = ctx.Original<void *>(0x404b20), e.release = ctx.Original<void *>(0x404d60);
    e.shutdown = ctx.Original<void *>(0x404ec0), e.playing = ctx.Original<void *>(0x404c60);
    e.volume = ctx.Original<void *>(0x404c50), e.pan = ctx.Original<void *>(0x404c40);
    e.setSource = ctx.Original<void *>(0x404da0), e.getSource = ctx.Original<void *>(0x404b40);
    e.elapsed = ctx.Original<void *>(0x404b90), e.setTarget = ctx.Original<void *>(0x404e30);
    return e;
}
Entries Ours()
{
    using A = nTSSG::cVideoBroadcastSoundEmitterProxyAdapters;
    Entries e;
    e.ctor = Code(&A::Construct), e.dtor = Code(&A::Destruct), e.deleting = Code(&A::DeletingDestructor);
    e.query = Code(&A::QueryInterface), e.addRef = Code(&A::AddRef), e.release = Code(&A::Release);
    e.shutdown = Code(&A::Shutdown), e.playing = Code(&A::IsPlaying), e.volume = Code(&A::GetVolume);
    e.pan = Code(&A::GetPan), e.setSource = Code(&A::SetDataSource), e.getSource = Code(&A::GetDataSource);
    e.elapsed = Code(&A::GetElapsedTime), e.setTarget = Code(&A::SetTarget);
    return e;
}

DIFF_TEST(VideoBroadcastProxy_Slots, 0x404a00)
{
    const Entries e[2] = {Image(ctx), Ours()};
    Run(ctx, false, e, "video broadcast proxy slots");
}

DIFF_TEST(VideoBroadcastProxy_Entries, 0x404a00)
{
    const Entries e[2] = {Image(ctx), Ours()};
    Run(ctx, true, e, "video broadcast proxy entries");
}

} // namespace
