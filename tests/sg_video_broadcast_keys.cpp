// nTSSG::cVideoBroadcastManager's file-name keys (lane 261124a): KeyFromFileName 0x2ab5e0 (the converter face's slot 4)
// and the directory group it takes, GroupOfDirectory 0x2ab9c0. Each side builds its manager with its own constructor
// (the image's 0x2a9ca0, ours the hook row's entry) and destroys it with its own destructor.
//   - VideoBroadcastKeys_Slots: KeyFromFileName through the object's converter table (+0x10): the image's table and
//     body on the original side, our compiler's on ours.
//   - VideoBroadcastKeys_Entries: KeyFromFileName at its RVA (`this` the converter face) against the hook row's entry,
//     and GroupOfDirectory at its RVA (the object; the path a cRZString by value, which the callee destroys).
// Per step, drawn: the file name (tests/sg_video_broadcast_fx.h's kFileNames: known extensions in any case, unknown,
// a hexadecimal type, none), whether the segment has its extension map, the map's extensions (per trial), the
// settings path at +0x30 (kSettingsPaths) and the three flag bytes +0x50..+0x52 (0, 1 or a drawn byte).
// Compared after each call: the answer (al; eax for the group), the four key words, the settings string's text and
// refcount word and the flag bytes, every fake's calls in order (the extension's length and text hash among them) and
// every delete as it happens (the temporaries' heap buffers).
// The image's operator new is the heap's; its deletes are recorded with ours (shape::DeleteRecorder).
// Narrowing (beyond what the game ensures, docs/lane/test.md): the file names are canonical absolute paths. A relative
// name makes cRZFileName's constructor resolve it against the current directory, which the harness does not give
// (every import is a trap); the game's names come from the directory walk, absolute.
// GroupOfDirectory's branch for a path not ending in a separator (it takes cRZFileName::GetDirectory) cannot be
// reached: cRZFileName::NormaliseSeparators 0x1c0f3b, called just before, always leaves the trailing separator.
#include "sg_video_broadcast_fx.h"

#include <iterator>
#include <string>

namespace {

using namespace vbfx;
using Mgr = nTSSG::cVideoBroadcastManager;
using A = nTSSG::cVideoBroadcastManagerAdapters;

template <typename T> void *Code(T fn) { return reinterpret_cast<void *>(fn); }

struct Entries {
    void *ctor, *dtor, *key, *group;
};

enum PathId : unsigned {
    pNoMap, pNoType, pMedia, pMedia50, pMedia51, pMediaInverted, pSettings, pSettings50, pOtherType, pGroupFound,
    pGroupNone, pGroupLong, kPaths
};
const char *const kPathNames[kPaths] = {
    "no extension map", "extension unknown", "media type", "media type (+0x50)", "media type (+0x51)",
    "media group inverted (+0x52)", "settings type", "settings type (+0x50)", "another type", "group (a directory)",
    "group (no separator before the last)", "group (a heap string)"};

uint8_t *gMgr;
uint32_t gOut[4];

uint32_t KNorm(uint32_t w)
{
    if (gMgr && w >= P(gMgr) && w < P(gMgr) + Mgr::kSize) return 0x0b000000u + (w - P(gMgr));
    if (w >= P(gOut) && w < P(gOut) + sizeof gOut) return 0x0e000000u + (w - P(gOut));
    return w;
}

void OnDelete(void *block) { Ev(kEvDelete, block == gMgr ? 0xb0 : 0xc0); }

std::string &PathOf(uint8_t *obj) { return *reinterpret_cast<std::string *>(obj + 0x34); }

void DumpState(Blob &b, uint8_t *obj)
{
    const std::string &path = PathOf(obj);
    b.push_back(uint32_t(path.size()));
    for (size_t i = 0; i < path.size(); i += 4) {
        uint32_t w = 0;
        std::memcpy(&w, path.data() + i, path.size() - i < 4 ? path.size() - i : 4);
        b.push_back(w);
    }
    b.push_back(Word(obj, 0x4c));
    b.push_back(Word(obj, 0x50) & 0xffffff);
    b.push_back(gEventCount);
    for (unsigned i = 0; i < gEventCount; ++i) b.push_back(gEvents[i]);
    gEventCount = 0;
}

uint8_t DrawFlag(std::mt19937 &draw)
{
    const uint32_t d = draw();
    return d % 4 == 0 ? uint8_t(d >> 8) : d % 4 == 1 ? 1 : 0;
}

using GroupFn = uint32_t(__fastcall *)(void *, void *, A::StringByValue);

void RunSide(Blob &b, bool entries, const Entries &e, uint32_t seed, Paths<kPaths> *paths)
{
    std::mt19937 draw(seed * 3 + 2), fill(seed * 7 + 5);
    StartManagerSide(draw);
    StartKeySide(draw);
    shape::DeleteRecorder deletes;
    deletes.Hook(&OnDelete);
    deletes.Begin();
    uint8_t *const obj = static_cast<uint8_t *>(::operator new(Mgr::kSize));
    for (uint32_t at = 0; at < Mgr::kSize; at += 4) *reinterpret_cast<uint32_t *>(obj + at) = fill() % 2 ? 0 : fill();
    CallFn(e.ctor, obj, 0, nullptr);
    gMgr = obj;
    gEventCount = 0;
    const unsigned steps = 4 + draw() % 12;
    for (unsigned i = 0; i < steps; ++i) {
        const bool group = entries && draw() % 3 == 0;
        b.push_back(0x5300u | (group ? 1u : 0u));
        const char *const settings = kSettingsPaths[draw() % kSettingsPathCount];
        PathOf(obj).assign(settings);
        obj[0x50] = DrawFlag(draw), obj[0x51] = DrawFlag(draw), obj[0x52] = DrawFlag(draw);
        gName.text = kFileNames[draw() % kFileNameCount];
        gMapSegment.hasMap = draw() % 6 != 0;
        gOut[0] = gOut[1] = gOut[2] = gOut[3] = 0x5a5a5a5a;
        uint32_t r;
        if (group) {
            const char *const text = kSettingsPaths[draw() % kSettingsPathCount];
            A::StringByValue arg;
            reinterpret_cast<cRZString *>(&arg)->Construct(text);
            r = reinterpret_cast<GroupFn>(e.group)(obj, nullptr, arg);
            b.push_back(r);
            if (paths) {
                paths->Hit(r == 0 ? pGroupNone : pGroupFound);
                if (std::strlen(text) > 15) paths->Hit(pGroupLong);
            }
        } else {
            const uint32_t w[3] = {P(&gName), P(gOut), P(&gMapSegment)};
            r = entries ? CallFn(e.key, obj + 0x10, 3, w) : vtfaces::CallSlot(obj + 0x10, 4, 3, w);
            b.push_back(r & 0xff);
            if (paths) {
                const uint32_t type = gOut[0];
                PathId path = !gMapSegment.hasMap ? pNoMap
                              : !(r & 0xff)        ? pNoType
                              : type == Mgr::kMediaType50   ? pMedia50
                              : type == Mgr::kMediaType51   ? pMedia51
                              : type == Mgr::kMediaType     ? pMedia
                              : type == Mgr::kSettingsType50 ? pSettings50
                              : type == Mgr::kSettingsType  ? pSettings
                                                            : pOtherType;
                paths->Hit(path);
                if ((r & 0xff) && obj[0x52] && (path == pMedia || path == pMedia50 || path == pMedia51)) paths->Hit(pMediaInverted);
            }
        }
        for (uint32_t o : gOut) b.push_back(KNorm(o));
        DumpState(b, obj);
    }
    CallFn(e.dtor, obj, 0, nullptr);
    deletes.End();
    b.push_back(0x5e00u);
    DumpState(b, obj);
    deletes.Release();
    ::operator delete(obj);
    gMgr = nullptr;
}

void Run(difftest::Context &ctx, bool entries, const Entries (&e)[2], const char *what)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    FakeAllocatorService allocator(ctx);
    Paths<kPaths> paths{kPathNames};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            out[side].reserve(1u << 14);
            RunSide(out[side], entries, e[side], seed, side == 0 ? &paths : nullptr);
        }
        if (!Same(ctx, out[0], out[1], what, seed)) return;
    }
    const uint64_t skip = entries ? 0 : (1ull << pGroupFound | 1ull << pGroupNone | 1ull << pGroupLong);
    paths.Check(ctx, what, skip);
}

Entries Image(difftest::Context &ctx)
{
    return {ctx.Original<void *>(0x2a9ca0), ctx.Original<void *>(0x2a9db0), ctx.Original<void *>(0x2ab5e0),
            ctx.Original<void *>(0x2ab9c0)};
}
Entries Ours() { return {Code(&A::Construct), Code(&A::Destruct), Code(&A::KeyFromFileName), Code(&A::GroupOfDirectory)}; }

DIFF_TEST(VideoBroadcastKeys_Slots, 0x2ab5e0)
{
    const Entries e[2] = {Image(ctx), Ours()};
    Run(ctx, false, e, "video broadcast keys slots");
}

DIFF_TEST(VideoBroadcastKeys_Entries, 0x2ab5e0)
{
    const Entries e[2] = {Image(ctx), Ours()};
    Run(ctx, true, e, "video broadcast keys entries");
}

} // namespace
