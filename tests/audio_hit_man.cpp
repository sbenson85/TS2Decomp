// Differential tests for cHitMan (src/audio/cHitMan.h; lane 261223zf), the whole class, and its two sound environment models
// (src/audio/cHitSemDefaults.h). See hit_audio_resources.h for how the sides run: the image's manager is made by the image's own
// factory (0xb2a343) and called through the game's three vtables, ours by ours and through the compiler's.
//
// The services (framework, sound system, resource manager, file system, debug information) and everything the game hands the
// manager (sounds, segments, models, a provider) are fakes that log. The script files' blocks, the control groups, the channels,
// the property sets and the players are real ones, each side's own. The random numbers' constructor (0x1b8bc8, tested by rz_random.cpp)
// is a stand-in on both sides that logs its seed: it asks the clock.
//
// Compared: every result, the calls with their arguments, every fake's count, and after each step the manager's plain words and
// its containers' sizes; the property sets Init makes, value by value; what is left on the heap.
//
// Not compared:
// - The words the image's constructor leaves as the memory had them: +0x2c (the sound system, until Init), +0x94 to +0x9f and
//   +0x11c, between 0xb2cdf3 and 0xb2ce9b. Ours clears them (DEVIATION(init)). Nothing reads the last two; UpdateSoundsForView
//   (0xb2e906) reads the first, so the test calls it after an Init only.
//
// Narrowings:
// - 0xb2df5c (LoadTrackData): the track table ends with its last tag or with the file, on a whole pair, and no file ends in the
//   middle of the first tag. The image compares words up to the last byte (0xb2e005) and reads pairs unchecked (0xb2e019,
//   0xb2e023), past the end otherwise; ours stops there (DEVIATION(ub-fix)). The game's script files have both tags.
// - 0xb2e73c (RemoveTrackFile): a name without a drive (a network path) fits in the buffer behind the data directory
//   and does not go above the root. 0xb2e7c6 takes the buffer unset otherwise, ours keeps the name (DEVIATION(ub-fix)). The
//   names are paths of files that were opened.
// - What a service has while it runs is there, for both sides call it unasked:
//   0xb2d344 (SetCurrentTrack) and 0xb2e42c (ClearCurrentTrack): the list Init makes (0xb2d358, 0xb2e430).
//   0xb2e598 (SetGlobal), 0xb2d9bc (GetGlobal) and 0xb2d5c0 (ClearDucking): the globals Init makes (0xb2e5b6, 0xb2d9d8, 0xb2d5d8).
//   0xb2da9a (GetSourceParameter): a provider (0xb2da9d).
//   0xb2da33 (GetEnvironmentModelAt): the index is below the count (0xb2da4a).
//   0xb2db22 (Init) and 0xb2d8e0 (GetHitList): the resource manager (0xb2dbef, 0xb2d948).
//   0xb2e6f2 (GetTrackAddress) and 0xb2d365 (AddToControlGroup): the registered manager (0xb2e714, 0xb2d377).
#include "hit_audio_resources.h"
#include "impfx.h"

#include "audio/HitTrackProperties.h"
#include "audio/cHitControlGroup.h"
#include "audio/cHitDebugInfo.h"
#include "audio/cHitMan.h"
#include "audio/cHitPropertySetResource.h"
#include "audio/cHitPropertySetTrackResource.h"
#include "audio/cHitTrackDataBlock.h"
#include "gz/HitRegisters.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertySet.h"
#include "gz/cGZSndSys.h"
#include "gz/cHitChannel.h"
#include "gz/cHitTrackPlayer.h"
#include "gz/cIGZSndFaces.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <iterator>
#include <list>
#include <map>

namespace {

using namespace hitfx;

template <uint32_t kOffset> const void *OurManagerTable() { return OurTable<cHitMan, kOffset>(); }
const vtpair::Entry kPairs[] = {
    {"cHitMan", cHitMan::kVTable, &OurManagerTable<0>},
    {"cHitMan+4", cHitMan::kUnknownVTable, &OurManagerTable<4>},
    {"cHitMan+0x1c", cHitMan::kHitManVTable, &OurManagerTable<0x1c>},
    {"cHitSem2dDefault", cHitSem2dDefault::kVTable, [] { return OurTable<cHitSem2dDefault, 0>(); }},
    {"cHitSem3dDefault", cHitSem3dDefault::kVTable, [] { return OurTable<cHitSem3dDefault, 0>(); }},
};
REGISTER_VT_PAIRS(kPairs);

enum : unsigned {
    kFramework, kFileSystem, kResources, kSounds, kDebugInfo, kPackage, kRecord, kFields, kRecordFile, kFile, kProvider, kPlayer,
    kSound, kSegment = kSound + 3, kModel = kSegment + 3, kEnd = kModel + 2,
};
static_assert(kEnd <= svcfx::kFakes);

constexpr uint32_t kManagerTag = 0x7e000000;
template <class T> T *At(uint32_t word) { return reinterpret_cast<T *>(uintptr_t(word)); }

// ---- one side's manager ----

int gSide;
uint8_t *gManager;
bool gInitialised; // at least once: the globals are there
bool gHasSounds, gHasDebugInfo, gHasResources;
std::vector<uint32_t> gKnown;               // the objects the manager made, in the order they were seen
std::vector<cIGZPersistResource *> gCached; // the sets Init put into the resource cache
std::vector<const uint8_t *> gBytes;        // the script files' bytes that Shutdown forgets

void *HitManFace() { return gManager + 0x1c; }
template <class R, class... A> R Own(unsigned slot, A... args) { return CallSlot<R>(gManager, slot, args...); }
template <class R, class... A> R HitMan(unsigned slot, A... args) { return CallSlot<R>(HitManFace(), slot, args...); }
template <class T> T &Member(uint32_t offset) { return *reinterpret_cast<T *>(gManager + offset); }
uint32_t &ManagerWord(uint32_t offset) { return Member<uint32_t>(offset); }

using Channels = std::list<cIGZSnd *>;
using Blocks = std::list<cIHitTrackDataBlock *>; // each a counted reference
using TypeGroups = std::map<uint32_t, std::list<uint32_t> *>;
Channels &TheChannels() { return Member<Channels>(0x64); }
Blocks &TrackData() { return Member<Blocks>(0x74); }

// Which object a pointer names: the same on both sides. For fakes, parts of the manager and what lives as long as it does.
uint32_t Who(const void *object)
{
    const uint32_t word = P(object);
    const bool ours = word >= P(gManager) && word < P(gManager) + sizeof(cHitMan);
    const bool fake = word >= P(&F(0)) && word < P(&F(0) + svcfx::kFakes);
    if (!word || ours || fake) return svcfx::Norm(word);
    const difftest::NotCounted bookkeeping;
    auto known = std::find(gKnown.begin(), gKnown.end(), word);
    if (known == gKnown.end()) known = gKnown.insert(known, word);
    return 0x500 + uint32_t(known - gKnown.begin());
}

uint32_t HandOut(uint32_t out, Obj &object)
{
    *At<void *>(out) = &object;
    ++object.refs;
    return 1;
}

uint32_t GetSystemService(Obj *, uint32_t *a)
{
    void *&out = *At<void *>(a[2]);
    Ev(P(out)); // cleared before
    switch (a[0]) {
    case cIHitMan::kServiceId:
        out = HitManFace();
        CallSlot<uint32_t>(out, 1);
        return 1;
    case cGZSndSys::kServiceId: return gHasSounds ? HandOut(a[2], F(kSounds)) : 0;
    case cHitDebugInfo::kServiceId: return gHasDebugInfo ? HandOut(a[2], F(kDebugInfo)) : 0;
    case kPersistResourceManagerService: return gHasResources ? HandOut(a[2], F(kResources)) : 0;
    default: return 0;
    }
}

uint32_t CacheResource(Obj *, uint32_t *a)
{
    auto *const resource = At<cIGZPersistResource>(a[1]);
    LogKey(*At<const cGZPersistResourceKey>(a[0]));
    LogKey(resource->GetKey());
    resource->AddRef();
    const difftest::NotCounted bookkeeping;
    gCached.push_back(resource);
    return 1;
}

// A list is there for the groups the seed chose; a sound stands for it. Only the answer's low byte counts.
uint32_t gListGroups;
uint32_t GetResource(Obj *, uint32_t *a)
{
    const auto &key = *At<const cGZPersistResourceKey>(a[0]);
    LogKey(key);
    if (!(gListGroups >> key.group % 32 & 1)) return 0x5500;
    *At<void *>(a[2]) = &F(kSound);
    return 0x5501;
}

// Every sound the system updates: two that take a view, one that does not.
uint32_t ForEachUpdateTarget(Obj *, uint32_t *a)
{
    const auto visit = At<bool __cdecl(void *, uint32_t, void *)>(a[0]);
    for (unsigned i = 0; i < 3; ++i) Ev(visit(&F(kSound + i), a[1], At<void>(a[2])));
    return 1;
}

// QueryInterface of a fake that answers one interface, value[0], with itself.
uint32_t QueryFake(Obj *self, uint32_t *a) { return a[0] == self->value[0] ? HandOut(a[1], *self) : 0x5500; }
void Answers(Obj &fake, uint32_t iid)
{
    fake.value[0] = iid;
    fake.Values("d");
    fake.Set(0, "dx", 0, &QueryFake); // the out-parameter is a local
}

constexpr uint32_t kSegmentIid = 0x1234;

// An import of the image that goes to Windows for the test's length.
struct RealImport {
    void **at;
    void *saved;
    explicit RealImport(const char *name) : at(GameAddress<void *>(impfx::FindImport(name))), saved(*at)
    {
        *at = reinterpret_cast<void *>(GetProcAddress(GetModuleHandleA("kernel32.dll"), name));
    }
    ~RealImport() { *at = saved; }
    RealImport(const RealImport &) = delete;
    RealImport &operator=(const RealImport &) = delete;
};

cRZRandom *__fastcall StandRandom(cRZRandom *random, void *, uint32_t seed)
{
    Ev(seed);
    *random = {1, 2, 3};
    return random;
}

struct Environment {
    Heap heap;
    svcfx::Globals globals;
    CurrentDirectory current;
    shape::StandIn random{0x1b8bc8, &cRZRandom::Construct, &StandRandom};
    // cRZFileName's constructor completes a relative path with these. They only read.
    RealImport currentDirectory{"GetCurrentDirectoryW"}, driveType{"GetDriveTypeW"}, fullPath{"GetFullPathNameW"};

    explicit Environment(difftest::Context &ctx) : heap(ctx)
    {
        gKnown.reserve(256);
        gCached.reserve(64);
        gBytes.reserve(256);
        globals.Set(0x10c9378, &F(kFramework));
        globals.Set(0x10f51c4, &F(kFileSystem));
        globals.Set(0x10f51bc, nullptr);
    }

    // A new side: the fakes, then its manager.
    void SetUp(difftest::Context &ctx, int side, std::mt19937 &rng)
    {
        globals.Set(0x10c9378, &F(kFramework));
        globals.Set(0x10f51bc, nullptr);
        gKnown.clear();
        gCached.clear();
        gBytes.clear();
        SetUpServices(rng);
        SetUpObjects(rng);

        gSide = side;
        gInitialised = false;
        gManager = side ? reinterpret_cast<uint8_t *>(cHitMan::Create()) : ctx.Original<uint8_t *(__cdecl *)()>(0xb2a343)();
        svcfx::AddRange(gManager, sizeof(cHitMan), kManagerTag);
        Ev(Own<uint32_t>(1));
    }

private:
    static void SetUpServices(std::mt19937 &rng)
    {
        gHasSounds = rng() % 8 != 0;
        gHasDebugInfo = rng() % 4 == 0;
        gHasResources = true;
        gListGroups = rng() & rng();
        F(kFramework).Set(5, "ddx", 0, &GetSystemService);
        F(kFileSystem).Set(4, "", "C:\\Game\\TSBin");
        F(kFileSystem).Set(7, "", rng() % 2 ? "C:\\Game\\TSBin" : "C:\\Game\\TSData\\");
        F(kResources).Set(3, "xdxdd", 0, &GetResource);
        F(kResources).Set(9, "xx", 0, &CacheResource);
        F(kSounds).Set(32, "xdd", 0, &ForEachUpdateTarget);
        F(kDebugInfo).Set(9, "xxd", 0, [](Obj *, uint32_t *a) {
            propfx::LogText(At<const cIGZString>(a[0])->ToChar());
            Ev(a[1] == P(TrackData().front()->GetBase()));
            return 1u;
        });
    }
    static void SetUpObjects(std::mt19937 &rng)
    {
        F(kProvider).Set(3, "ddx", 0, [](Obj *, uint32_t *a) {
            *At<uint32_t>(a[2]) = a[0] * 3 + a[1];
            return 0x5500 | (a[0] & 1);
        });
        for (unsigned i = 0; i < 3; ++i) {
            Answers(F(kSound + i), i < 2 ? cIGZSndViewUpdateTarget::kIid : 0x99);
            // UpdateForView: a sound's volume depends on the highest ducking priority, which is the new one by now
            F(kSound + i).Set(3, "", 0, [](Obj *, uint32_t *) {
                Ev(HitMan<uint32_t>(32, uint32_t(hit::kRegDuckPriority)));
                return 1u;
            });
            // Finish: one sound comes back as a sequence group's (what Shutdown's second clear, 0xb2e6bd, is for)
            F(kSound + i).Set(9, "", 1, i ? nullptr : +[](Obj *self, uint32_t *) {
                HitMan<void>(38, 1u, self);
                return 1u;
            });
            Answers(F(kSegment + i), kSegmentIid);
        }
        for (unsigned i = 0; i < 2; ++i) {
            Answers(F(kModel + i), cIHitSem::kIid);
            F(kModel + i).Set(3, "", i ? rng() % 3 : hittrack::kSem2dDefault);
        }
    }
};

// The manager in the form it has between calls.
void LogManager()
{
    LogVTable(gManager, 0, gSide, cHitMan::kVTable);
    LogVTable(gManager, 4, gSide, cHitMan::kUnknownVTable);
    LogVTable(gManager, 0x1c, gSide, cHitMan::kHitManVTable);
    LogVTable(gManager, 0xc4, gSide, cHitSem2dDefault::kVTable);
    LogVTable(gManager, 0xf0, gSide, cHitSem3dDefault::kVTable);
    for (const uint32_t offset : {0x8, 0xc, 0x10, 0x14, 0x34, 0x3c, 0x60, 0x68, 0x70, 0x78, 0x7c, 0x84, 0xa8, 0xb0, 0xb8, 0xc0, 0xc8, 0xec,
                                  0xf4, 0x118})
        Ev(ManagerWord(offset));
    for (const uint32_t offset : {0x18, 0x20, 0x21}) Ev(gManager[offset]);
    if (gInitialised) Ev(Who(At<void>(ManagerWord(0x2c))));
    for (const uint32_t offset : {0x30, 0x40, 0x44, 0x48, 0x4c, 0x50, 0x54}) Ev(ManagerWord(offset) != 0);
    Ev(Who(At<void>(ManagerWord(0x58))));
    propfx::LogText(Member<cRZString>(0xc4 + 8).ToChar());
    propfx::LogText(Member<cRZString>(0xf0 + 8).ToChar());
}

bool Init(void *face, unsigned slot)
{
    gInitialised = true;
    return CallSlot<bool>(face, slot);
}

// Shutdown drops the blocks without their bytes (an original bug, on both sides): the test frees them.
bool Shutdown(void *face, unsigned slot)
{
    if (gManager[0x20])
        for (cIHitTrackDataBlock *const block : TrackData()) {
            const difftest::NotCounted bookkeeping;
            gBytes.push_back(block->GetBase());
        }
    const bool answer = CallSlot<bool>(face, slot);
    for (const uint8_t *const bytes : gBytes) delete[] bytes;
    gBytes.clear();
    return answer;
}

// The last Release. What the manager leaves behind (original bugs, on both sides) the test frees: the control groups and, without a
// Shutdown, the lists.
void Destroy(bool shutDown)
{
    std::vector<cIHitControlGroup *> groups;
    for (const auto &[id, group] : Member<std::map<int32_t, cIHitControlGroup *>>(0xac)) groups.push_back(group);
    for (cIGZSnd *const channel : Channels(TheChannels())) HitMan<void>(19, channel);
    if (shutDown) {
        Ev(Init(gManager, 8));
        Ev(Shutdown(gManager, 9));
        LogManager();
    }
    auto *const current = Own<std::list<void *> *>(18);
    std::vector<std::list<uint32_t> *> typeGroups;
    for (const auto &[type, list] : Member<TypeGroups>(0xbc)) typeGroups.push_back(list);
    Ev(typeGroups.empty());
    Ev(Own<uint32_t>(2));
    if (current) Ev(uint32_t(current->size()));
    delete current;
    for (std::list<uint32_t> *const list : typeGroups) delete list;
    for (cIHitControlGroup *const group : groups) Ev(group->Release());
    for (cIGZPersistResource *const resource : gCached) Ev(resource->Release());
}

void Query(uint32_t face, uint32_t riid)
{
    void *out = At<void>(kUntouched);
    const bool answered = CallSlot<bool>(gManager + face, 0, riid, &out);
    Ev(answered);
    Ev(P(out) == kUntouched ? kUntouched : P(out) - P(gManager));
    if (answered) Ev(CallSlot<uint32_t>(out, 2));
}

// ---- the script files' blocks ----

const char *const kBlockNames[] = {"C:\\ONE.HIT",         "C:\\GAME\\TSBIN\\TWO.HIT", "C:\\GAME\\TSBIN\\\\\\SERVER\\TWO.HIT",
                                   "C:\\Game\\TSData\\two.hit", "D:\\SUB\\THREE.HIT"};

// A block with two tracks and sixteen bytes. It is ours on both sides.
cHitTrackDataBlock *NewBlock(uint32_t firstTrack, const char *name)
{
    auto *const block = new cHitTrackDataBlock;
    block->SetData(new uint8_t[16], 16);
    block->AddTrack(firstTrack, firstTrack * 2 % 16);
    block->AddTrack(firstTrack + 1, 3);
    block->SetFileName(cRZString(name));
    return block;
}

void LogBlocks()
{
    for (cIHitTrackDataBlock *const block : TrackData()) {
        cRZString name;
        block->GetFileName(name);
        propfx::LogText(name.ToChar());
        Ev(block->GetSize());
    }
}

// ---- the steps ----

constexpr uint32_t kFaces[] = {0, 4, 0x1c};
constexpr Slot kServiceSlots[] = {{3, 0, 'w'}, {5, 0, 'w'}, {6, 0, 'b'}, {10, 1, 'b'}, {11, 1, 'b'}, {12, 0, 'w'}};
constexpr Slot kFlagSlots[] = {{7, 0, 'b'}, {8, 0, 'b'}, {25, 0, 'w'}, {28, 2, 'w'}};

using Step = void (*)(std::mt19937 &rng);
const Step kSteps[] = {
    [](std::mt19937 &rng) {
        for (const uint32_t face : kFaces) Query(face, std::array{1u, cIHitMan::kIid, cIGZSystemService::kIID, 0x77u}[rng() % 4]);
    },
    [](std::mt19937 &rng) {
        const uint32_t face = kFaces[rng() % 3];
        Ev(CallSlot<uint32_t>(gManager + face, 1));
        Ev(CallSlot<uint32_t>(gManager + face, 2));
    },
    [](std::mt19937 &rng) {
        gManager[0x21] = uint8_t(rng() % 2);
        CallPlainSlots(gManager, kServiceSlots, rng);
        CallPlainSlots(HitManFace(), kFlagSlots, rng);
    },
    // the service
    [](std::mt19937 &rng) { Ev(rng() % 2 ? Init(gManager, 8) : Init(HitManFace(), 3)); },
    [](std::mt19937 &rng) { Ev(rng() % 2 ? Shutdown(gManager, 9) : Shutdown(HitManFace(), 4)); },
    [](std::mt19937 &) {
        if (gInitialised) HitMan<void>(5);
    },
    // ducking: before the first Init it does nothing
    [](std::mt19937 &rng) {
        HitMan<void>(40, &F(kSound + rng() % 3), std::array{0u, 1u, 5u, 32u, 0xffffffffu}[rng() % 5]);
        for (unsigned i = 0; i < 3; ++i) Ev(HitMan<uint32_t>(41, &F(kSound + i)));
        Ev(HitMan<uint32_t>(42));
    },
    [](std::mt19937 &rng) {
        if (!gInitialised) return;
        if (rng() % 2) HitMan<void>(43);
        else Ev(HitMan<bool>(6));
        Ev(HitMan<uint32_t>(32, 0x1bu));
    },
    [](std::mt19937 &rng) {
        if (!gInitialised) return;
        constexpr std::array<uint32_t, 4> kIds{0x1b, 0, hit::kDuckPriority, 0x99};
        if (rng() % 2) Ev(HitMan<bool>(31, kIds[rng() % 3], uint32_t(rng())));
        for (const uint32_t id : kIds) Ev(HitMan<uint32_t>(32, id));
    },
    // the channels
    [](std::mt19937 &rng) {
        cIGZSnd *channel = At<cIGZSnd>(kUntouched);
        Ev(HitMan<bool>(18, uint32_t(rng()), &channel));
        Ev(channel == TheChannels().back());
        LogVTable(channel, 0, gSide, cHitChannel::kVTable);
    },
    [](std::mt19937 &rng) {
        const uint32_t index = rng() % (TheChannels().size() + 1);
        void *const channel = index < TheChannels().size() ? static_cast<void *>(*std::next(TheChannels().begin(), index)) : &F(kSound);
        HitMan<void>(19, channel);
        Ev(std::find(TheChannels().begin(), TheChannels().end(), channel) == TheChannels().end());
    },
    [](std::mt19937 &rng) {
        void *player = nullptr;
        const uint32_t riid = std::array{cIHitTrackPlayer::kIid, cIGZSnd::kIid, 1u}[rng() % 3];
        Ev(HitMan<bool>(16, riid, &player));
        Ev(CallSlot<uint32_t>(player, 2));
    },
    // the sound environment models
    [](std::mt19937 &rng) {
        const uint32_t kind = rng() % 4;
        void *const model = kind < 2 ? static_cast<void *>(&F(kModel + kind)) : gManager + (kind == 2 ? 0xc4 : 0xf0);
        Ev(HitMan<bool>(20, model));
    },
    [](std::mt19937 &rng) {
        if (rng() % 8 == 0) Ev(HitMan<bool>(22));
        else Ev(HitMan<bool>(21, std::array{0u, 1u, 2u, hittrack::kSem2dDefault, hittrack::kSem3dDefault}[rng() % 5]));
    },
    [](std::mt19937 &rng) {
        for (const uint32_t id : {0u, 1u, 2u, hittrack::kSem2dDefault, hittrack::kSem3dDefault}) {
            Ev(Who(HitMan<void *>(23, id)));
            void *out = At<void>(kUntouched);
            const bool answered = HitMan<bool>(24, id, rng() % 3 ? cIHitSem::kIid : 0x99u, &out);
            Ev(answered);
            if (!answered) continue;
            Ev(Who(out));
            CallSlot<uint32_t>(out, 2);
        }
        const uint32_t count = HitMan<uint32_t>(25);
        for (uint32_t i = 0; i < count; ++i) Ev(Who(HitMan<void *>(26, i)));
    },
    // chance
    [](std::mt19937 &rng) {
        for (uint32_t i = 0; i < 3; ++i) ManagerWord(0x88 + 4 * i) = rng();
        Ev(HitMan<uint32_t>(27, int32_t(rng() % 200) + 100, int32_t(rng() % 200) - 100));
    },
    // the source parameters
    [](std::mt19937 &rng) {
        if (rng() % 2) Ev(HitMan<bool>(34, rng() % 3 ? &F(kProvider) : nullptr));
        Ev(Who(HitMan<void *>(35)));
        if (!HitMan<void *>(35)) return;
        uint32_t out = kUntouched;
        Ev(HitMan<bool>(33, uint32_t(rng() % 100), uint32_t(rng() % 100), &out));
        Ev(out);
    },
    // the control groups
    [](std::mt19937 &rng) {
        auto *const group = HitMan<cHitControlGroup *>(36, int32_t(rng() % 7) - 3);
        Ev(Who(group));
        LogVTable(group, 0, gSide, cHitControlGroup::kVTable);
        Ev(uint32_t(group->mGroupId));
        Ev(uint32_t(group->mRefCount));
    },
    [](std::mt19937 &rng) {
        const int32_t id = int32_t(rng() % 7) - 3;
        Ev(HitMan<bool>(37, id, int32_t(rng() % 5) - 2));
        for (const int32_t number : HitMan<cHitControlGroup *>(36, id)->mNumbers) Ev(uint32_t(number));
    },
    // the sequence groups
    [](std::mt19937 &rng) {
        if (rng() % 2) HitMan<void>(38, uint32_t(rng() % 4), rng() % 5 ? &F(kSound + rng() % 3) : nullptr);
        for (uint32_t group = 0; group < 4; ++group) {
            void *track = At<void>(kUntouched);
            Ev(HitMan<bool>(39, group, &track));
            Ev(Who(track));
        }
    },
    // the segments
    [](std::mt19937 &rng) {
        if (rng() % 3) HitMan<void>(44, uint32_t(rng() % 4), &F(kSegment + rng() % 3));
        else HitMan<void>(46, uint32_t(rng() % 4));
        auto *const segments = HitMan<cIHitMan::SegmentMap *>(48);
        Ev(P(segments) - P(gManager));
        for (const auto &[group, segment] : *segments) {
            Ev(group);
            Ev(Who(segment.Get()));
        }
        for (uint32_t i = 0; i < 3; ++i) Ev(HitMan<uint32_t>(47, &F(kSegment + i)));
    },
    [](std::mt19937 &rng) {
        void *out = At<void>(kUntouched);
        const bool answered = HitMan<bool>(45, uint32_t(rng() % 4), rng() % 3 ? kSegmentIid : 0x99u, &out);
        Ev(answered);
        if (!answered) return;
        Ev(Who(out));
        CallSlot<uint32_t>(out, 2);
    },
    // the groups of a resource type
    [](std::mt19937 &rng) {
        Ev(HitMan<bool>(49, rng() % 3 ? cHitMan::kHitListType : uint32_t(rng() % 3), uint32_t(rng() % 6)));
        for (const auto &[type, groups] : Member<TypeGroups>(0xbc)) {
            Ev(type);
            for (const uint32_t group : *groups) Ev(group);
        }
    },
    [](std::mt19937 &rng) {
        void *out = At<void>(kUntouched);
        Ev(HitMan<bool>(17, uint32_t(rng()), uint32_t(rng()), uint32_t(rng()), &out));
        Ev(P(out) == kUntouched ? kUntouched : Who(out));
    },
    // the tracks to finish at the end
    [](std::mt19937 &rng) {
        auto *const tracks = Own<std::list<void *> *>(18);
        Ev(tracks != nullptr);
        if (!tracks) return;
        if (rng() % 3 == 0) tracks->push_back(&F(kSound)); // more than the class itself puts there
        Ev(Own<bool>(rng() % 3 ? 16 : 17, rng() % 5 ? &F(kSound + rng() % 3) : nullptr));
        for (const void *const track : *tracks) Ev(Who(track));
    },
    // errors
    [](std::mt19937 &rng) {
        const auto first = Member<cIHitMan::ErrorFunction>(0xa0);
        if (rng() % 2)
            HitMan<void>(29, static_cast<cIHitMan::ErrorFunction>([](cIHitTrackPlayer *player, const char *text) {
                Ev(Who(player));
                propfx::LogText(text);
            }));
        F(kPlayer).Set(3, "", &F(kSound)); // AsSnd
        F(kPlayer).Set(16, "");            // SetFailed
        HitMan<void>(30, &F(kPlayer), "an error's text");
        HitMan<void>(29, first);
    },
    // the script files
    [](std::mt19937 &rng) {
        if (rng() % 6 == 0) return Ev(HitMan<bool>(12, nullptr));
        cHitTrackDataBlock *const block = NewBlock(rng() % 5, kBlockNames[rng() % std::size(kBlockNames)]);
        for (uint32_t i = 0; i <= rng() % 2; ++i) Ev(HitMan<bool>(12, static_cast<cIHitTrackDataBlock *>(block))); // twice: once in it
        Ev(uint32_t(block->mRefCount));
        LogBlocks();
    },
    [](std::mt19937 &) { Ev(HitMan<bool>(12, &F(kSegment))); }, // no block: it does not have the interface
    [](std::mt19937 &rng) {
        if (TrackData().empty()) return Ev(HitMan<bool>(13, nullptr));
        cIHitTrackDataBlock *const block = *std::next(TrackData().begin(), rng() % TrackData().size());
        const uint8_t *const bytes = block->GetBase();
        Ev(HitMan<bool>(13, block));
        delete[] bytes; // which it does not take along
        LogBlocks();
    },
    [](std::mt19937 &) {
        for (uint32_t id = 0; id < 7; ++id) {
            cIHitTrackDataBlock *block = At<cIHitTrackDataBlock>(kUntouched);
            uint32_t offset = kUntouched;
            const bool found = HitMan<bool>(14, id, &block, &offset);
            Ev(found);
            Ev(offset);
            Ev(found ? uint32_t(std::distance(TrackData().begin(), std::find(TrackData().begin(), TrackData().end(), block))) : P(block));
            const uint8_t *const address = HitMan<const uint8_t *>(15, id);
            Ev(address ? P(address) - P(block->GetBase()) : kUntouched);
        }
    },
    [](std::mt19937 &rng) {
        static const char *const kNames[] = {"C:\\one.hit", "c:\\GAME\\tsbin\\Two.hit", "D:\\sub\\three.hit",
                                             "four.hit",    "\\\\server\\two.hit",      "\\\\server\\four.hit"};
        const cRZString name(kNames[rng() % std::size(kNames)]);
        Ev(HitMan<bool>(11, static_cast<const cIGZString *>(&name)));
        LogBlocks();
    },
};

} // namespace

DIFF_TEST(HitMan_Slots, 0xb2a343, 0xb2cdc7, 0xb2cfe0, 0xb2d1f6, 0xb2e1bb, 0xb2da94, 0xb2db22, 0xb2e5ec, 0xb2d344, 0xb2e42c, 0xb2e906,
          0xb2d697, 0xb2e176, 0xb2e73c, 0x9c5993, 0xb2e33d, 0xb2e46e, 0xb2daa2, 0xb2e6f2, 0xb2d8e0, 0xb2d42c, 0xb2d83e, 0xb2e2ee, 0xb2e448,
          0xb2e3fe, 0xb2d9e9, 0xb2da08, 0xb2da33, 0xb2e2d6, 0xb2db0f, 0xb2daf4, 0xb2e598, 0xb2d9bc, 0xb2da9a, 0xb2e32c, 0xb2d488, 0xb2d365,
          0xb2e5c6, 0xb2da5f, 0xb2d5e3, 0xb2d662, 0xb2d58f, 0xb2d5c0, 0xb2d2f8, 0xb2d810, 0xb2e409, 0xb2d8a7, 0xb2d3b0)
{
    CheckSlots(ctx, cHitMan::kVTable, {{0, 0xb2e1bb}, {5, 0xb2da94}, {8, 0xb2db22}, {9, 0xb2e5ec}, {13, 0xb2d6cb}, {14, 0xb2e07c},
                                       {15, 0xb2df5c}, {16, 0xb2d344}, {17, 0xb2e42c}, {18, 0x1457d0}});
    CheckSlots(ctx, cHitMan::kUnknownVTable, {{0, 0xb2e216}, {3, 0xb2d1cf}});
    CheckSlots(ctx, cHitMan::kHitManVTable,
               {{0, 0xb2e21e},  {3, 0xb2de1f},  {4, 0xb2e6ea},  {5, 0xb2e906},  {6, 0xb2e176},  {7, 0x144910},  {8, 0x24b3e0},  {9, 0xb2de2f},
                {10, 0xb2de27}, {11, 0xb2e73c}, {12, 0xb2e33d}, {13, 0xb2e46e}, {14, 0xb2daa2}, {15, 0xb2e6f2}, {16, 0xb2d56f}, {17, 0xb2d8e0},
                {18, 0xb2d42c}, {19, 0xb2d83e}, {20, 0xb2e2ee}, {21, 0xb2e448}, {22, 0xb2e3fe}, {23, 0xb2d9e9}, {24, 0xb2da08}, {25, 0x16e970},
                {26, 0xb2da33}, {27, 0xb2e2d6}, {28, 0x6c6a0},  {29, 0x239740}, {30, 0xb2db0f}, {31, 0xb2e598}, {32, 0xb2d9bc}, {33, 0xb2da9a},
                {34, 0xb2e32c}, {36, 0xb2d488}, {37, 0xb2d365}, {38, 0xb2e5c6}, {39, 0xb2da5f}, {40, 0xb2d5e3}, {41, 0xb2d662}, {42, 0xb2d58f},
                {43, 0xb2d5c0}, {44, 0xb2d2f8}, {45, 0xb2d810}, {46, 0xb2e409}, {47, 0xb2d8a7}, {48, 0x418be0}, {49, 0xb2d3b0}});
    Environment environment(ctx);
    for (uint32_t seed = 0; seed < 3000 && ctx.failures.empty(); ++seed) {
        Compare(ctx, "manager", seed, [&](int side) {
            std::mt19937 rng(seed);
            environment.SetUp(ctx, side, rng);
            LogManager();
            if (rng() % 4) Ev(Init(gManager, 8));
            for (int step = 0; step < 16; ++step) {
                const unsigned index = rng() % std::size(kSteps);
                Ev(0x57e90000 + index);
                kSteps[index](rng);
                LogManager();
            }
            Destroy(rng() % 3 != 0);
        });
    }
}

namespace {

// The set a resource is, value by value.
void LogSet(cIGZPersistResource *resource)
{
    cRZAutoRefCount<cIGZPropertySetUint32> set;
    Ev(resource->QueryInterface(0xebb10cdd, set.AsPPVoid()));
    Ev(resource->GetRefCount());
    for (cGZPropertyEntry &entry : static_cast<cGZPropertySetUint32 *>(set.Get())->mEntries) {
        Ev(entry.mKey);
        Ev(reinterpret_cast<cIGZAny *>(entry.mValue)->GetType());
        Ev(shape::Word(&entry, 8));
    }
}

} // namespace

// The three sets of an Init, and which of them the manager keeps where.
DIFF_TEST(HitMan_InitSets, 0xb2db22)
{
    Environment environment(ctx);
    for (uint32_t seed = 0; seed < 8; ++seed) {
        Compare(ctx, "Init's sets", seed, [&](int side) {
            std::mt19937 rng(seed);
            environment.SetUp(ctx, side, rng);
            for (uint32_t round = 0; round <= seed % 2; ++round) { // the second time over the first one's
                Ev(Init(gManager, 8));
                for (cIGZPersistResource *const resource : gCached) LogSet(resource);
                for (const uint32_t offset : {0x40, 0x44, 0x48, 0x4c, 0x50, 0x54}) {
                    void *resource = nullptr;
                    CallSlot<bool>(At<void>(ManagerWord(offset)), 0, cIHitResource::kPersistResourceIid, &resource);
                    LogKey(static_cast<cIGZPersistResource *>(resource)->GetKey());
                    CallSlot<uint32_t>(resource, 2);
                }
                Ev(Shutdown(gManager, 9));
                LogManager();
            }
            Destroy(true);
        });
    }
}

// ---- loading script files ----

namespace {

std::vector<uint8_t> gFileBytes;
size_t gFileAt;

void SetUpFile(const cRZString &path)
{
    gFileAt = 0;
    F(kFile).Set(25, "", static_cast<const cIGZString *>(&path));
    F(kFile).Set(7, "", uint32_t(gFileBytes.size()));
    F(kFile).Set(9, "", 0, [](Obj *, uint32_t *) { gFileAt = 0; return 0u; });
    F(kFile).Set(14, "xd", 0, [](Obj *, uint32_t *a) {
        const size_t size = std::min<size_t>(a[1], gFileBytes.size() - gFileAt);
        if (size) std::memcpy(At<void>(a[0]), gFileBytes.data() + gFileAt, size);
        gFileAt += size;
        return 1u;
    });
    F(kFile).Set(5, "", 1);
}

void PutWord(uint32_t word)
{
    for (int i = 0; i < 4; ++i) gFileBytes.push_back(uint8_t(word >> 8 * i));
}

void MakeScript(std::mt19937 &rng)
{
    constexpr uint32_t kFirstTag = 0x50544e45, kLastTag = 0x544e4545;
    const difftest::NotCounted bookkeeping;
    gFileBytes.clear();
    // No P: the first tag, "ENTP", may start in these bytes but is never whole before the table.
    for (uint32_t i = rng() % 12; i > 0; --i) gFileBytes.push_back("NTENTENE\0xy"[rng() % 11]);
    if (rng() % 8 == 0) return PutWord(0x2e2e2e2e); // no table
    if (rng() % 8 == 0) PutWord(kLastTag);          // before the first one it means nothing
    PutWord(kFirstTag);
    for (uint32_t i = rng() % 6; i > 0; --i) {
        PutWord(rng() % 5 ? rng() % 8 : kFirstTag);
        PutWord(rng() % 5 ? rng() : kLastTag);
    }
    if (rng() % 4 == 0) return; // no last tag
    PutWord(kLastTag);
    for (uint32_t i = rng() % 3 * 8 + rng() % 3; i > 0; --i) gFileBytes.push_back(uint8_t(rng() % 0x40));
}

// The newest block, with what it has of the file.
void LogNewestBlock()
{
    Ev(uint32_t(TrackData().size()));
    if (TrackData().empty()) return;
    const auto *const block = static_cast<cHitTrackDataBlock *>(TrackData().front());
    LogVTable(block, 0, gSide, cHitTrackDataBlock::kVTable);
    Ev(uint32_t(block->mRefCount));
    Ev(block->mSize);
    propfx::LogText(block->mFileName.ToChar());
    Ev(std::equal(gFileBytes.begin(), gFileBytes.end(), block->mData, block->mData + block->mSize));
    for (const auto &[id, offset] : std::map<uint32_t, uint32_t>(block->mTracks.begin(), block->mTracks.end())) {
        Ev(id);
        Ev(offset);
    }
}

const char *const kPaths[] = {
    "C:\\hit\\audio.hit", "d:\\a\\b.HIT", "C:\\Program Files\\The Sims\\Sound\\main.hit", "\\\\server\\share\\x.hit", "\\\\s\\t",
    "relative.hit",       "sub\\two.hit", "E:/slashes/y.hit",
};

} // namespace

// 0xb2df5c, with 0xb29d53 (the debug information service).
DIFF_TEST(HitMan_LoadTrackData, 0xb2df5c, 0xb29d53)
{
    Environment environment(ctx);
    gFileBytes.reserve(256);
    for (uint32_t seed = 0; seed < 400 && ctx.failures.empty(); ++seed) {
        Compare(ctx, "load track data", seed, [&](int side) {
            std::mt19937 rng(seed);
            environment.SetUp(ctx, side, rng);
            environment.globals.Set(0x10c9378, rng() % 5 ? &F(kFramework) : nullptr);
            for (uint32_t file = 0; file <= seed % 2; ++file) {
                MakeScript(rng);
                const cRZString path(kPaths[rng() % std::size(kPaths)]);
                SetUpFile(path);
                Ev(Own<bool>(15, &F(kFile)));
                LogNewestBlock();
            }
            environment.globals.Set(0x10c9378, &F(kFramework));
            Destroy(rng() % 2 != 0);
        });
    }
}

// 0xb2d6cb
DIFF_TEST(HitMan_ParseResourceKey, 0xb2d6cb)
{
    static const char *const kParts[] = {"12345678", "abcdef01", "ABCDEF99", "00000000", "0x123456", "1234567", "0", "_",
                                         "g",        " ",        "ff",       "\xe9"};
    Environment environment(ctx);
    for (uint32_t seed = 0; seed < 3000 && ctx.failures.empty(); ++seed) {
        Compare(ctx, "resource key", seed, [&](int side) {
            std::mt19937 rng(seed);
            environment.SetUp(ctx, side, rng);
            std::string text;
            for (uint32_t i = rng() % 9; i > 0; --i) text += kParts[rng() % (rng() % 2 ? 3 : std::size(kParts))];
            const cRZString name(text.c_str());
            cGZPersistResourceKey key{kUntouched, kUntouched, kUntouched, kUntouched};
            Ev(Own<bool>(13, &name, &key));
            LogKey(key);
            Destroy(false);
        });
    }
}

namespace {

bool gHasPackage, gRecordOpens, gHasFields, gHasRecordFile;

uint32_t __fastcall GetClassObject(void *, void *, uint32_t classId, uint32_t iid, void **out)
{
    Ev(classId);
    Ev(iid);
    Ev(P(*out)); // cleared before
    return gHasRecordFile ? HandOut(P(out), F(kRecordFile)) : 0;
}
cIGZCOM *__cdecl StandGZCOM()
{
    static void *const table[] = {nullptr, nullptr, nullptr, reinterpret_cast<void *>(&GetClassObject)};
    static void *const *registry = table;
    return reinterpret_cast<cIGZCOM *>(&registry);
}

// The way from a key to a record read as a file, which may end at every step.
void SetUpRecord(std::mt19937 &rng)
{
    gHasPackage = rng() % 6 != 0;
    gRecordOpens = rng() % 6 != 0;
    gHasFields = rng() % 6 != 0;
    gHasRecordFile = rng() % 6 != 0;
    F(kResources).Set(34, "xx", 0, [](Obj *, uint32_t *a) {
        LogKey(*At<const cGZPersistResourceKey>(a[0]));
        return gHasPackage ? HandOut(a[1], F(kPackage)) : 0u;
    });
    F(kPackage).Set(22, "xxd", 0, [](Obj *, uint32_t *a) {
        LogKey(*At<const cGZPersistResourceKey>(a[0]));
        return gRecordOpens ? HandOut(a[1], F(kRecord)) : 0u;
    });
    F(kRecord).Set(0, "dx", 0, [](Obj *, uint32_t *a) { return gHasFields ? HandOut(a[1], F(kFields)) : 0u; });
    F(kRecordFile).Set(3, "p", 1);
    F(kRecordFile).Set(5, "", &F(kFile));
}

} // namespace

// By the slot of each face.
DIFF_TEST(HitMan_LoadTrackResource, 0xb2e07c, 0xb2de27)
{
    Environment environment(ctx);
    const shape::StandIn registry{0x1ae18d, &GZCOM, &StandGZCOM};
    gFileBytes.reserve(256);
    for (uint32_t seed = 0; seed < 600 && ctx.failures.empty(); ++seed) {
        Compare(ctx, "track resource", seed, [&](int side) {
            std::mt19937 rng(seed);
            environment.SetUp(ctx, side, rng);
            gHasResources = rng() % 8 != 0;
            MakeScript(rng);
            const cRZString path(kPaths[rng() % std::size(kPaths)]);
            SetUpFile(path);
            SetUpRecord(rng);
            const cGZPersistResourceKey key = RandomKey(rng);
            Ev(rng() % 2 ? Own<bool>(14, &key) : HitMan<bool>(10, &key));
            LogNewestBlock();
            gHasResources = true;
            Destroy(rng() % 2 != 0);
        });
    }
}

namespace {

std::string SandboxFile(const std::string &name)
{
    std::string path;
    for (const wchar_t c : difftest::SandboxPath(std::wstring(name.begin(), name.end()))) path += char(c);
    return path;
}
void WriteScript(const std::string &path)
{
    const HANDLE file = CreateFileA(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    DWORD written = 0;
    if (file == INVALID_HANDLE_VALUE || !WriteFile(file, gFileBytes.data(), DWORD(gFileBytes.size()), &written, nullptr)) {
        std::fprintf(stderr, "audio_hit_man.cpp: cannot write %s\n", path.c_str());
        std::abort();
    }
    CloseHandle(file);
}
std::string Capitals(std::string text)
{
    for (char &c : text)
        if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
    return text;
}

} // namespace

// Real files, named in small letters and in capitals (only those are known the second time), one that is not there, and one whose
// name is a resource's key, with the record or without.
DIFF_TEST(HitMan_AddTrackFile, 0xb2de2f)
{
    Environment environment(ctx);
    const shape::StandIn registry{0x1ae18d, &GZCOM, &StandGZCOM};
    gFileBytes.reserve(256);
    const std::string kScript = SandboxFile("hitman_script.hit"), kKeyNamed = SandboxFile("0b8d821a_fc45caf7_00001234.hit");
    const std::string kNames[] = {kScript, Capitals(kScript), kKeyNamed, SandboxFile("hitman_none.hit")};
    for (uint32_t seed = 0; seed < 300 && ctx.failures.empty(); ++seed) {
        Compare(ctx, "track file", seed, [&](int side) {
            std::mt19937 rng(seed);
            environment.SetUp(ctx, side, rng);
            MakeScript(rng);
            {
                const difftest::NotCounted bookkeeping;
                WriteScript(kScript);
                WriteScript(kKeyNamed);
            }
            SetUpRecord(rng);
            const cRZString recordPath(kPaths[0]);
            for (int step = 0; step < 4; ++step) {
                SetUpFile(recordPath);
                const cRZString name(kNames[rng() % std::size(kNames)].c_str());
                Ev(HitMan<bool>(9, static_cast<const cIGZString *>(&name)));
                LogNewestBlock();
                if (rng() % 3 == 0) Ev(HitMan<bool>(11, static_cast<const cIGZString *>(&name)));
                Ev(uint32_t(TrackData().size()));
            }
            Destroy(rng() % 2 != 0);
        });
    }
}

// ---- the sound environment models ----

namespace {

// A track's or a channel's registers. Every call is logged; a register the test did not set answers with its number.
class Registers : public Counted<cIGZSndRegisterSet, cIGZSndRegisterSet::kIid> {
public:
    uint32_t name;
    bool answer;
    std::map<uint32_t, uint32_t> values;

    Registers(uint32_t aName, bool anAnswer) : name(aName), answer(anAnswer) {}
    bool SetRegister(uint32_t id, uint32_t value, bool quiet) override
    {
        for (const uint32_t word : {evSet + name, id, value, uint32_t(quiet)}) Ev(word);
        return answer;
    }
    uint32_t GetRegister(uint32_t id) override
    {
        Ev(evGet + name);
        Ev(id);
        const auto known = values.find(id);
        return known != values.end() ? known->second : id * 0x10001;
    }
    void NotifyRegisterChanged(uint32_t, bool) override { Unexpected("NotifyRegisterChanged"); }
    bool HasRegister(uint32_t) override { Unexpected("HasRegister"); }
    bool SetRegisterFloat(uint32_t, float, bool) override { Unexpected("SetRegisterFloat"); }
    float GetRegisterFloat(uint32_t) override { Unexpected("GetRegisterFloat"); }
};

} // namespace

// The manager's own two, with the ducking global set or not.
DIFF_TEST(HitSemDefaults_Slots, 0xb37e0f, 0xb37c29, 0xb37e9e, 0xb37cfe)
{
    CheckSlots(ctx, cHitSem2dDefault::kVTable, {{0, 0xb2e266}, {1, 0x886f4}, {2, 0x886f4}, {5, 0xb37e0f}, {6, 0xb37c29}, {7, 0xb2d270}});
    CheckSlots(ctx, cHitSem3dDefault::kVTable, {{0, 0xb2e266}, {1, 0x886f4}, {2, 0x886f4}, {5, 0xb37e9e}, {6, 0xb37cfe}, {7, 0xb2d295}});
    Environment environment(ctx);
    for (uint32_t seed = 0; seed < 2000 && ctx.failures.empty(); ++seed) {
        Compare(ctx, "environment model", seed, [&](int side) {
            std::mt19937 rng(seed);
            environment.SetUp(ctx, side, rng);
            Ev(Init(gManager, 8));
            environment.globals.Set(0x10f51bc, HitManFace());
            Registers track(1, true), channel(2, rng() % 2 != 0);
            const uint32_t kVolumes[] = {0, 1, 0x200, 0x400, 0x401, 0xffffffff, uint32_t(-0x333), 0x10000, uint32_t(rng())};
            track.values[hit::kRegVolume] = kVolumes[rng() % std::size(kVolumes)];
            track.values[hit::kRegExternalVolume] = kVolumes[rng() % std::size(kVolumes)];
            track.values[hit::kRegMaxDistance] = rng() % 2 * 700;
            track.values[hit::kRegMinDistance] = rng() % 2 * 60;
            track.values[hit::kRegReferenceDistance] = rng() % 3;
            track.values[hit::kDuckPriority] = uint32_t(int32_t(rng() % 5) - 2);
            if (rng() % 3) Ev(HitMan<bool>(31, uint32_t(hit::kDuckPriority), int32_t(rng() % 5) - 2));

            void *const model = gManager + (seed % 2 ? 0xf0 : 0xc4);
            auto *const from = static_cast<cIGZSndRegisterSet *>(&track), *const to = static_cast<cIGZSndRegisterSet *>(&channel);
            Ev(CallSlot<bool>(model, 6, from, to));
            Ev(CallSlot<bool>(model, 5, from, to));
            Ev(CallSlot<bool>(model, 5, from, from));

            for (const unsigned slot : {1u, 2u, 3u}) Ev(CallSlot<uint32_t>(model, slot));
            cRZString name("before");
            Ev(CallSlot<bool>(model, 4, static_cast<cIGZString *>(&name)));
            propfx::LogText(name.ToChar());
            void *out = nullptr;
            Ev(CallSlot<bool>(model, 0, cIHitSem::kIid, &out));
            Ev(Who(out));
            environment.globals.Set(0x10f51bc, nullptr);
            Destroy(true);
        });
    }
}

namespace {

// One made alone in a block that is not zero, and destroyed there: `flags` 1 frees the block too.
template <class Sem> void CheckSemLife(difftest::Context &ctx, uint32_t constructor, uint32_t flags)
{
    Compare(ctx, "environment model's life", flags, [&](int side) {
        void *const memory = RawBlock(sizeof(Sem));
        if (side) ::new (memory) Sem;
        else ctx.Original<void *(__thiscall *)(void *)>(constructor)(memory);
        LogVTable(memory, 0, side, Sem::kVTable);
        const auto *const sem = static_cast<const Sem *>(memory);
        Ev(sem->mRefCount);
        Ev(sem->mId);
        propfx::LogText(sem->mName.ToChar());
        Ev(CallSlot<void *>(memory, 7, flags) == memory);
        if (!(flags & 1)) ::operator delete(memory);
    });
}

} // namespace

DIFF_TEST(HitSemDefaults_Life, 0xb2cf0c, 0xb2cf34, 0xb2cf5c, 0xb2d270, 0xb2d295)
{
    const Heap heap(ctx);
    for (const uint32_t flags : {0u, 1u}) {
        CheckSemLife<cHitSem2dDefault>(ctx, 0xb2cf0c, flags);
        CheckSemLife<cHitSem3dDefault>(ctx, 0xb2cf34, flags);
    }
}
