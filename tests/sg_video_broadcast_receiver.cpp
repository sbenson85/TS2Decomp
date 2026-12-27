// nTSSG::cVideoBroadcastReceiver (lane 261124a): two scripted tests on a receiver each side builds itself (the
// original side with the image's constructor 0x404210, ours with the hook row's entry).
//   - VideoBroadcastReceiver_Slots: the six slots of its table (cRZUnknown's, slot 3 its own deleting destructor)
//     called through the object's table: the image's 0xdc22a4 on the original side, our compiler's on ours; the
//     non-virtual members called as the channel calls them, the image's bodies against ours (the members directly).
//   - VideoBroadcastReceiver_Entries: the seven hooked RVAs called directly (ctx.Original) against the hook rows'
//     entry points.
// Per trial a script (the same on both sides): an AddRef (count 0 to 1), then drawn steps: CreateRenderer, the
// stream set (either fake stream or none; the image's folded 0x4043a0 against our SetStream), Start, Stop,
// ReleaseObjects, and (slots) AddRef, Release while the count stays above 1, QueryInterface, RemoveRef while above 1,
// RefCount. The fakes (tests/sg_video_broadcast_fx.h) log every call; the services, the event objects, the answers
// of the sound manager and renderer, the stream's format, the volume and the TV object's owner words are drawn per
// trial. The constructor's flag words carry drawn high bytes (the image reads their low byte only). Then the end:
// Releases down to deletion, slot 3 with flag 1 (freed) or 0 (kept), or (entries) the destructor alone.
// Compared after each step: the answer (al for the bools; none for the void stream set: not a narrowing, it has no
// output), the object's words (our table recorded as the image's, the instance as the receiver's tag), the fakes'
// counts, the event objects' held objects and every call logged; at the end the deletes (the object; the size) and
// the object when kept.
#include "sg_video_broadcast_fx.h"

#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"

namespace {

using namespace vbfx;
using Receiver = nTSSG::cVideoBroadcastReceiver;

enum Op : uint8_t {
    kCreateRenderer, kSetStream, kStart, kStop, kReleaseObjects, kAddRef, kRelease, kQuery, kRemoveRef, kRefCount, kOps
};
enum PathId : unsigned {
    pRenderer, pRendererNone, pStream, pStreamNone, pStartIdle, pStartNoStream, pStartNoEvent, pStartRefused,
    pAttachRefused, pPlayRefused, pStartPlayed, pStartEventMissing, pVolumeRead, pVolumeDefault, pStopPlaying,
    pStopIdle, pReleaseObjects, pOwnerWritten, pOwnerFew, pOwnerNoObject, pOwnerNoGlobals, pAddRef, pRelease, pQuery,
    pRemoveRef, pRefCount, pEndRelease, pEndFreed, pEndKept, pEndDestruct, kPaths
};
const char *const kPathNames[kPaths] = {
    "CreateRenderer (a renderer)", "CreateRenderer (none)", "stream set", "stream cleared", "Start (no renderer or manager)",
    "Start (no stream)", "Start (no open event)", "Start (manager refused)", "Start (attach refused)",
    "Start (play refused)", "Start (played)", "Start (attach or play event missing)", "volume read", "volume default",
    "Stop (playing)", "Stop (idle)", "ReleaseObjects", "owner word written", "owner word (too few words)",
    "owner word (no object)", "owner word (no globals)", "AddRef", "Release (kept)", "QueryInterface", "RemoveRef",
    "RefCount", "deleted by Release", "slot 3 (1)", "slot 3 (0)", "destructor"};

struct Step {
    Op op;
    uint32_t a;
};

void OnDelete(void *block) { Ev(kEvDelete, block == gRcvObj ? 0xb0 : 0xc0); }

// The hooked RVAs (and the folded stream setter) and our entries.
struct Entries {
    void *ctor, *dtor, *deleting, *createRenderer, *setStream, *releaseObjects, *start, *stop;
};
template <typename T> void *Code(T fn) { return reinterpret_cast<void *>(fn); }

// Our side's stream setter: the member the channel's inlined call is (the image's 0x4043a0 is folded, never hooked).
void __fastcall OurSetStream(Receiver *self, void *, cIGZUnknown *stream) { self->SetStream(stream); }
// The slots test's member calls on ours: the members themselves, as the channel calls them.
bool __fastcall OurCreateRenderer(Receiver *self, void *) { return self->CreateRenderer(); }
bool __fastcall OurReleaseObjects(Receiver *self, void *) { return self->ReleaseObjects(); }
bool __fastcall OurStart(Receiver *self, void *) { return self->Start(); }
bool __fastcall OurStop(Receiver *self, void *) { return self->Stop(); }

void DumpObject(Blob &b, const uint8_t *obj)
{
    for (uint32_t at = 0; at < Receiver::kSize; at += 4) b.push_back(RcvNorm(Word(obj, at)));
}

void RunSide(Blob &b, bool entries, const Entries &e, const Step *steps, unsigned count, unsigned end,
             const uint32_t (&ctorArgs)[5], uint32_t seed, Paths<kPaths> *paths)
{
    std::mt19937 draw(seed * 3 + 2), fill(seed * 7 + 5);
    StartReceiverSide(draw);
    shape::DeleteRecorder deletes;
    deletes.Hook(&OnDelete);
    auto *const obj = static_cast<uint8_t *>(::operator new(Receiver::kSize));
    for (uint32_t at = 0; at < Receiver::kSize; at += 4) *reinterpret_cast<uint32_t *>(obj + at) = fill() % 2 ? 0 : fill();
    gRcvObj = obj;
    using Ctor = uint32_t(__fastcall *)(void *, void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
    const uint32_t made = reinterpret_cast<Ctor>(e.ctor)(obj, nullptr, ctorArgs[0], ctorArgs[1], ctorArgs[2], ctorArgs[3],
                                                         ctorArgs[4]);
    b.push_back(RcvNorm(made));
    DumpObject(b, obj);
    for (unsigned i = 0; i < count; ++i) {
        const Step &s = steps[i];
        Op op = s.op;
        if ((op == kRelease || op == kRemoveRef) && Word(obj, 4) < 2) op = kAddRef;
        if (entries && op >= kAddRef) op = kStart;
        const bool hadRenderer = Word(obj, 0xc) != 0, hadStream = Word(obj, 8) != 0, playing = Word(obj, 0x10) != 0;
        unsigned before[kRcvEventKinds];
        std::memcpy(before, gRcvCalls, sizeof before);
        b.push_back(0x5300u | op);
        uint32_t r = 0, w[2] = {};
        bool isVoid = false;
        switch (op) {
        case kCreateRenderer: r = CallFn(e.createRenderer, obj, 0, w); break;
        case kSetStream:
            w[0] = s.a % 3 == 2 ? 0 : P(&gRcvStreams[s.a % 3]);
            CallFn(e.setStream, obj, 1, w);
            isVoid = true;
            break;
        case kStart: r = CallFn(e.start, obj, 0, w); break;
        case kStop: r = CallFn(e.stop, obj, 0, w); break;
        case kReleaseObjects: r = CallFn(e.releaseObjects, obj, 0, w); break;
        case kAddRef: r = vtfaces::CallSlot(obj, 1, 0, w); break;
        case kRelease: r = vtfaces::CallSlot(obj, 2, 0, w); break;
        case kQuery: {
            static uint32_t out;
            out = 0x5a5a5a5a;
            const uint32_t iids[] = {1, Receiver::kRendererIid, 0, 0x12345678};
            w[0] = s.a % 5 ? iids[s.a % 4] : s.a, w[1] = P(&out);
            r = vtfaces::CallSlot(obj, 0, 2, w) & 0xff;
            b.push_back(RcvNorm(out));
            if (r && out == P(obj)) vtfaces::CallSlot(obj, 2, 0, w); // the count the answer took, given back
            break;
        }
        case kRemoveRef: r = vtfaces::CallSlot(obj, 4, 0, w); break;
        case kRefCount: r = vtfaces::CallSlot(obj, 5, 0, w); break;
        default: break;
        }
        const bool boolAnswer = op <= kReleaseObjects;
        b.push_back(isVoid ? 0 : boolAnswer ? r & 0xff : RcvNorm(r));
        DumpObject(b, obj);
        DumpReceiverFakes(b);
        if (!paths) continue;
        auto delta = [&](RcvEvent k) { return gRcvCalls[k - kEvGetService] - before[k - kEvGetService]; };
        const bool manager = !gRcvFrameworkNull && gRcvSoundManager.present;
        switch (op) {
        case kCreateRenderer: paths->Hit(Word(obj, 0xc) ? pRenderer : pRendererNone); break;
        case kSetStream: paths->Hit(w[0] ? pStream : pStreamNone); break;
        case kStart: {
            const unsigned posts = delta(kEvRendererPost), stops = delta(kEvRequest27);
            if (!hadRenderer || !manager) paths->Hit(pStartIdle);
            else if (!hadStream) paths->Hit(pStartNoStream);
            else if (!delta(kEvRequest22)) paths->Hit(pStartNoEvent);
            else if (!(r & 0xff) && !posts && !stops) paths->Hit(pStartRefused);
            else if (stops && posts == 1) paths->Hit(pAttachRefused);
            else if (stops && posts == 2) paths->Hit(pPlayRefused);
            else if (posts == 2) paths->Hit(pStartPlayed);
            else paths->Hit(pStartEventMissing);
            if (delta(kEvRequest22)) paths->Hit(delta(kEvGetProperty) && gRcvSettings.hasKey ? pVolumeRead : pVolumeDefault);
            break;
        }
        case kStop: paths->Hit(hadRenderer && manager && playing ? pStopPlaying : pStopIdle); break;
        case kReleaseObjects: paths->Hit(pReleaseObjects); break;
        case kAddRef: paths->Hit(pAddRef); break;
        case kRelease: paths->Hit(pRelease); break;
        case kQuery: paths->Hit(pQuery); break;
        case kRemoveRef: paths->Hit(pRemoveRef); break;
        case kRefCount: paths->Hit(pRefCount); break;
        default: break;
        }
        if (op == kStart || op == kStop) {
            if (delta(kEvOwnerWord)) paths->Hit(pOwnerWritten);
            else if (delta(kEvOwnerCount)) paths->Hit(pOwnerFew);
            else if (delta(kEvObjectOf)) paths->Hit(pOwnerNoObject);
            else if (gRcvGlobalsNull && (op == kStop || (r & 0xff))) paths->Hit(pOwnerNoGlobals);
        }
    }
    // The end, the delete window around it alone (the blob is reserved: nothing of the test's is freed in it).
    uint32_t r = 0, w[1] = {end == 1 ? 1u : 0u};
    deletes.Begin();
    switch (end) {
    case 0:
        while (Word(obj, 4) > 1) b.push_back(vtfaces::CallSlot(obj, 2, 0, w));
        r = vtfaces::CallSlot(obj, 2, 0, w);
        break;
    case 1:
    case 2: r = RcvNorm(entries ? CallFn(e.deleting, obj, 1, w) : vtfaces::CallSlot(obj, 3, 1, w)); break;
    default: CallFn(e.dtor, obj, 0, w); break;
    }
    deletes.End();
    b.push_back(r);
    DumpDeletes(b, deletes, obj);
    const bool freed = deletes.Deleted(obj);
    if (!freed) DumpObject(b, obj);
    DumpReceiverFakes(b);
    deletes.Release();
    if (!freed) ::operator delete(obj);
    gRcvObj = nullptr;
    if (paths) paths->Hit(pEndRelease + end);
}

void Run(difftest::Context &ctx, bool entries, const Entries (&e)[2], const char *what)
{
    FakeAllocatorService allocator(ctx);
    shape::StandIn service{0x14323fu, &RZFramework, &RcvStandService};
    shape::StandIn director{0x1ae18du, &GZCOM, &RcvStandDirector};
    shape::StandIn singleton{0x20ddfbu, &TSGlobals, &RcvStandGlobals};
    Paths<kPaths> paths{kPathNames};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed * 5 + 1);
        Step steps[40];
        const unsigned count = 6 + rng() % 34;
        for (unsigned i = 0; i < count; ++i) {
            Step &s = steps[i];
            // Mostly the members (Start and Stop the most), the cRZUnknown slots now and then.
            static const Op kWeighted[] = {kCreateRenderer, kCreateRenderer, kSetStream, kSetStream, kStart, kStart,
                                           kStart,          kStart,         kStop,      kStop,      kReleaseObjects, kAddRef,
                                           kRelease,        kQuery,         kRemoveRef, kRefCount};
            s.op = i == 0 ? kAddRef : kWeighted[rng() % std::size(kWeighted)];
            s.a = rng();
        }
        // The receiver id, the owner value, the sound channel, the two flags (their low bytes drawn 0, 1 or other).
        uint32_t ctorArgs[5] = {rng() % 4 ? rng() % 0x400 : rng(), rng(), rng(), rng(), rng()};
        for (unsigned k = 3; k < 5; ++k) {
            const uint32_t low = rng() % 3 == 0 ? 0 : rng() % 2 ? 1 : 1 + rng() % 255;
            ctorArgs[k] = (rng() % 2 ? rng() & 0xffffff00u : 0) | low;
        }
        const unsigned end = rng() % (entries ? 4 : 3);
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            out[side].reserve(1u << 16);
            RunSide(out[side], entries, e[side], steps, count, end, ctorArgs, seed, side == 0 ? &paths : nullptr);
        }
        if (!Same(ctx, out[0], out[1], what, seed)) return;
    }
    uint64_t skip = entries ? (1ull << pAddRef | 1ull << pRelease | 1ull << pQuery | 1ull << pRemoveRef |
                               1ull << pRefCount)
                            : 1ull << pEndDestruct;
    paths.Check(ctx, what, skip);
}

Entries Image(difftest::Context &ctx)
{
    Entries e;
    e.ctor = ctx.Original<void *>(0x404210), e.dtor = ctx.Original<void *>(0x404280);
    e.deleting = ctx.Original<void *>(0x4042f0), e.createRenderer = ctx.Original<void *>(0x404310);
    e.setStream = ctx.Original<void *>(0x4043a0), e.releaseObjects = ctx.Original<void *>(0x4043d0);
    e.start = ctx.Original<void *>(0x404400), e.stop = ctx.Original<void *>(0x404880);
    return e;
}
Entries Ours(bool entries)
{
    using A = nTSSG::cVideoBroadcastReceiverAdapters;
    Entries e;
    e.ctor = Code(&A::Construct), e.dtor = Code(&A::Destruct), e.deleting = Code(&A::DeletingDestructor);
    e.setStream = Code(&OurSetStream);
    if (entries) {
        e.createRenderer = Code(&A::CreateRenderer), e.releaseObjects = Code(&A::ReleaseObjects);
        e.start = Code(&A::Start), e.stop = Code(&A::Stop);
    } else {
        e.createRenderer = Code(&OurCreateRenderer), e.releaseObjects = Code(&OurReleaseObjects);
        e.start = Code(&OurStart), e.stop = Code(&OurStop);
    }
    return e;
}

DIFF_TEST(VideoBroadcastReceiver_Slots, 0x404210)
{
    const Entries e[2] = {Image(ctx), Ours(false)};
    Run(ctx, false, e, "video broadcast receiver slots");
}

DIFF_TEST(VideoBroadcastReceiver_Entries, 0x404210)
{
    const Entries e[2] = {Image(ctx), Ours(true)};
    Run(ctx, true, e, "video broadcast receiver entries");
}

} // namespace
