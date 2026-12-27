// Differential tests for cTSUIThumbnailFactory (src/ui/cTSUIThumbnailFactory.h) and the picture records its factories store
// (src/ui/ThumbnailRecordIO.h), lane 261222zz. Its subclass cTSUIThumbnailFactorySceneBased: ui_thumbnail_factory_scene.cpp.
//
// The class is abstract, so each side's constructor builds one on raw memory and the functions run through its vtables, on
// three routes: the original's constructor and tables, ours (the constructor and the compiler's tables), and the game's
// tables as they are with the hook rows in (tests/hooked_table.h: the adapters, and every shared body still the game's).
// Every slot both faces fill runs, the shared bodies too. The outside is recording fakes (tests/drawfx_core.h) answering from
// a script seeded with the case; a byte answer has junk in its high bytes. Every side's log holds what the calls asked of
// the outside, the object's fields and each fake's reference count after the object is gone.
//
// Stood in for on both sides (each verified by its own tests): GZCOM 0x1ae18d; ReadPicture 0xb70db0 and WritePicture
// 0xb71120 under the class's slots. The class's lock is a fake that logs Lock and Unlock.
//
// Narrowings:
// - 0x7cab15 CreateInstance: an image resource always answers cIGZPersistBufferResource (0x6f1568e). The original calls
//   the face it asked for without a check, and the only factory registered for the type makes such resources.
// - 0x7cacd5 WriteRecord: the persist system always hands out a resource manager and an image resource a buffer; the original
//   dereferences both unchecked.
// - 0xb70db0 ReadPicture: a record that has a next marker after its application segments and whose buffer locks in one of
//   the two formats with alpha holds a whole picture's alpha. WritePicture 0xb71120 is the records' only writer and always
//   stores all of it; with less, the original reads past the end of its vector. Truncated records are tested: the
//   failed read ends the call before the alpha is used.
// - 0xb71120 WritePicture: the image writer leaves at least one byte in the record when it says it wrote the picture (the
//   original's `size - 1` wraps on an empty one, and it then reads outside the vector).
// - 0xb70db0, 0xb71120: the calls that only ask the buffer for its size, format, address and stride are not compared one by
//   one (their answers do not change during a call; the original asks again for each row).
#include "code_patch.h"
#include "difftest.h"
#include "drawfx_core.h"
#include "hooked_table.h"
#include "shape.h"
#include "ts_services_fixture.h" // AllocatorScope
#include "vt_pairs.h"

#include "gz/Gimex.h"
#include "gz/cGZGimexFactory.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistBufferResource.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "ui/ThumbnailRecordIO.h"
#include "ui/cTSUIThumbnailFactory.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <new>
#include <random>
#include <vector>

namespace {

using drawfx::Fake;
using drawfx::Iface;
using drawfx::Note;
using drawfx::Ptr;
using drawfx::Ret;
using drawfx::Slot;
using Factory = cTSUIThumbnailFactory;
using U = uint32_t;

const vtpair::Entry kPairs[] = {
    {"cTSUIThumbnailFactory", Factory::kVTable, &Factory::OwnVTable},
    {"cTSUIThumbnailFactory_factory", Factory::kFactoryVTable, &Factory::OwnFactoryVTable},
};
REGISTER_VT_PAIRS(kPairs);

// ---- the fakes' interfaces ----

struct Used {
    unsigned slot;
    const char *name;
    const char *kinds;
};
constexpr unsigned CountWords(const char *kinds)
{
    unsigned n = 0;
    for (; *kinds; ++kinds)
        if (*kinds < '0' || *kinds > '9') ++n;
    return n;
}
template <size_t N> constexpr std::array<Slot, N> Slots(std::initializer_list<Used> used)
{
    std::array<Slot, N> out{};
    for (Slot &s : out) s = Slot{0, Ret::Int, false, "", ""};
    out[0] = Slot{2, Ret::Int, true, "QueryInterface", "ua"};
    out[1] = Slot{0, Ret::Int, true, "AddRef", ""};
    out[2] = Slot{0, Ret::Int, true, "Release", ""};
    for (const Used &u : used) out[u.slot] = Slot{uint8_t(CountWords(u.kinds)), Ret::Int, true, u.name, u.kinds};
    return out;
}
#define FAKE_IFACE(id, count, ...)                                                                                   \
    constexpr auto id##Slots = Slots<count>({__VA_ARGS__});                                                          \
    constexpr Iface id = {#id, count, id##Slots.data(), false, drawfx::kTestTable}

FAKE_IFACE(kFramework, 6, {5, "GetSystemService", "uua"});
FAKE_IFACE(kCom, 13, {3, "GetClassObject", "uua"});
FAKE_IFACE(kPersist, 75, {3, "GetResourceManager", ""});
FAKE_IFACE(kManager, 54, {22, "FindFactoryByType", "ua"});
FAKE_IFACE(kResourceFactory, 7, {4, "CreateInstanceByType", "uuauu"});
FAKE_IFACE(kResource, 12, {4, "SetKey", "W4"});
FAKE_IFACE(kImage, 6, {3, "GetBuffer", ""}, {4, "QueryBuffer", "ua"});
FAKE_IFACE(kRecord, 19, {3, "GetKey", ""});
FAKE_IFACE(kSerial, 62, {3, "AsPersistDBRecord", ""}, {27, "GetFieldVoid", "uu"}, {51, "SetFieldVoid", "uu"},
           {55, "SeekAbsolute", "u"}, {56, "SeekRelative", "u"});
FAKE_IFACE(kBuffer, 40, {6, "Lock", "u"}, {7, "Unlock", "u"}, {9, "GetWidth", ""}, {10, "GetHeight", ""},
           {15, "GetNativeColorType", "u"}, {34, "GetColorSurfaceBits", ""}, {35, "GetColorSurfaceStride", ""});
FAKE_IFACE(kGimex, 21, {15, "ReadDBRecord", "auau"}, {19, "WriteDBRecord", "uuau"});
FAKE_IFACE(kUnknown, 3, {0, "QueryInterface", "ua"});
FAKE_IFACE(kLock, 3, {1, "Lock", ""}, {2, "Unlock", ""});

// Not compared: where the callers' own memory is (the record handlers note what goes through it), and the buffer's constant
// answers (see the header comment).
bool IsQuiet(const drawfx::Call &c)
{
    if (c.iface == &kSerial) return c.slot == 27 || c.slot == 51;
    if (c.iface == &kGimex) return c.slot == 19;
    if (c.iface == &kBuffer) return c.slot >= 9;
    return false;
}

// ---- the world ----

constexpr uint32_t kFrameworkCell = 0x10c9378, kManagerCell = 0x10cc2d8, kPersistCell = 0x10faf6c;
constexpr uint32_t kOtherIid = 0x1234;

struct World {
    std::mt19937 args;   // the call's arguments and the state
    std::mt19937 script; // the fakes' answers, in call order

    Fake framework, com, persist, manager, imageFactory, resource, image, record, serial, buffer, gimex, context[2], unknown,
        lock;
    cGZPersistResourceKey key;

    std::vector<uint8_t> file; // the record's bytes
    int32_t position;
    std::vector<uint8_t> jpeg; // what the image writer writes
    std::vector<uint8_t> pixels;
    uint32_t width, height, stride, format;

    alignas(8) uint8_t object[sizeof(Factory)];
    uint32_t lockTable;
    void *out;

    Factory *factory() { return reinterpret_cast<Factory *>(object); }

    uint32_t Below(uint32_t n) { return args() % n; }
    bool Chance(uint32_t percent) { return args() % 100 < percent; }
    template <class T, size_t N> T Of(const T (&list)[N]) { return list[args() % N]; }
    Fake *Or(Fake &fake, uint32_t percentNull) { return Chance(percentNull) ? nullptr : &fake; }
    // A byte answer with junk above it.
    uint32_t Truth(uint32_t percent)
    {
        static const uint32_t yes[] = {1, 0x101, 0xab01}, no[] = {0, 0x100, 0xcafe0000};
        const bool answer = script() % 100 < percent;
        const uint32_t junk = script() % 3;
        return answer ? yes[junk] : no[junk];
    }
};
World gW;

bool Yes(uint32_t answer) { return (answer & 0xff) != 0; }
void Give(uint32_t out, Fake &fake)
{
    ++fake.refs;
    void *const object = &fake;
    std::memcpy(reinterpret_cast<void *>(uintptr_t(out)), &object, sizeof(object));
}
uint32_t GiveIf(uint32_t percent, uint32_t out, Fake &fake)
{
    const uint32_t answer = gW.Truth(percent);
    if (Yes(answer)) Give(out, fake);
    return answer;
}
uint32_t Hash(const void *data, size_t size)
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < size; ++i) h = (h ^ static_cast<const uint8_t *>(data)[i]) * 16777619u;
    return h;
}

uint32_t ReadFile(Fake &, const uint32_t *a)
{
    const auto left = static_cast<int32_t>(gW.file.size()) - gW.position;
    const bool there = gW.position >= 0 && a[1] <= 0x7fffffff && static_cast<int32_t>(a[1]) <= left;
    Note("GetFieldVoid", {uint32_t(gW.position), a[1], there});
    if (!there) return 0xab00;
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gW.file.data() + gW.position, a[1]);
    gW.position += static_cast<int32_t>(a[1]);
    return 0xcd01;
}

uint32_t WriteFile(Fake &, const uint32_t *a)
{
    const auto *const bytes = reinterpret_cast<const uint8_t *>(uintptr_t(a[0]));
    Note("SetFieldVoid", {a[1], Hash(bytes, a[1])});
    gW.file.assign(bytes, bytes + a[1]);
    return gW.Truth(80);
}

void BuildWorld(uint32_t seed)
{
    gW.args.seed(seed);
    gW.script.seed(seed * 7919 + 1);
    gW.out = nullptr;
    drawfx::AddRange(gW.object, sizeof(gW.object), 0x71000000);
    drawfx::AddRange(&gW.out, 4, 0x72000000);
    gW.key = {gW.args(), gW.args(), gW.args(), gW.args()};

    gW.framework.Reset<kFramework>(200);
    gW.framework.On(5, [](Fake &, const uint32_t *a) { return GiveIf(95, a[2], gW.manager); });
    gW.com.Reset<kCom>(201);
    gW.com.On(3, [](Fake &, const uint32_t *a) { return GiveIf(85, a[2], gW.gimex); });
    gW.persist.Reset<kPersist>(202);
    gW.persist.Returns(3, &gW.manager);
    gW.manager.Reset<kManager>(203);
    gW.manager.On(22, [](Fake &, const uint32_t *a) { return GiveIf(85, a[1], gW.imageFactory); });
    gW.imageFactory.Reset<kResourceFactory>(204);
    if (gW.Chance(85)) gW.imageFactory.AddFace(cIGZGimexFactory::kIid, gW.gimex);
    gW.imageFactory.On(4, [](Fake &, const uint32_t *a) { return GiveIf(85, a[2], gW.resource); });
    gW.resource.Reset<kResource>(205);
    gW.resource.AddFace(cIGZPersistBufferResource::kIid, gW.image);
    gW.resource.AddFace(Factory::kIdResourceIface, gW.resource);
    gW.image.Reset<kImage>(206);
    gW.image.On(3, [](Fake &, const uint32_t *) { return ++gW.buffer.refs, shape::P(&gW.buffer); });
    gW.image.On(4, [](Fake &, const uint32_t *a) { return GiveIf(85, a[1], gW.buffer); });
    gW.record.Reset<kRecord>(207);
    gW.record.Returns(3, &gW.key);
    gW.record.AddFace(Factory::kIdSerialRecord, gW.serial);
    gW.serial.Reset<kSerial>(208);
    gW.serial.Returns(3, &gW.record);
    gW.serial.On(27, &ReadFile);
    gW.serial.On(51, &WriteFile);
    gW.serial.On(55, [](Fake &, const uint32_t *a) { return gW.position = static_cast<int32_t>(a[0]), 1u; });
    gW.serial.On(56, [](Fake &, const uint32_t *a) { return gW.position += static_cast<int32_t>(a[0]), 1u; });
    gW.position = static_cast<int32_t>(gW.Below(5));
    gW.gimex.Reset<kGimex>(209);
    gW.gimex.On(15, [](Fake &, const uint32_t *) { return gW.Truth(92); });
    // The record is the caller's own cRAMWriteRecord, with the game's tables or ours.
    gW.gimex.On(19, [](Fake &, const uint32_t *a) {
        auto *const target = reinterpret_cast<cIGZPersistDBSerialRecord *>(uintptr_t(a[0]));
        const cGZPersistResourceKey &key = target->AsPersistDBRecord()->GetKey();
        Note("WriteDBRecord", {a[1], Ptr(a[2]), a[3], key.type, key.group, key.instance, key.resource});
        target->SetFieldVoid(gW.jpeg.data(), static_cast<uint32_t>(gW.jpeg.size()));
        return gW.Truth(92);
    });
    gW.buffer.Reset<kBuffer>(210);
    gW.buffer.On(6, [](Fake &, const uint32_t *) { return gW.Truth(90); });
    gW.buffer.On(9, [](Fake &, const uint32_t *) { return gW.width; });
    gW.buffer.On(10, [](Fake &, const uint32_t *) { return gW.height; });
    gW.buffer.On(15, [](Fake &, const uint32_t *a) {
        const uint32_t type[2] = {gW.format, 32};
        std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), type, sizeof(type));
        return a[0];
    });
    gW.buffer.On(34, [](Fake &, const uint32_t *) { return shape::P(gW.pixels.data()); });
    gW.buffer.On(35, [](Fake &, const uint32_t *) { return gW.stride; });
    for (unsigned i = 0; i < 2; ++i) gW.context[i].Reset<kUnknown>(211 + i);
    gW.unknown.Reset<kUnknown>(213);
    if (gW.Chance(85)) gW.unknown.AddFace(cIGZPersistBufferResource::kIid, gW.image);
    gW.lock.Reset<kLock>(214);
}

// ---- stand-ins ----

cIGZCOM *__cdecl StandGZCOM() { return reinterpret_cast<cIGZCOM *>(&gW.com); }
U __cdecl StandRead(void *record, void *buffer, uint32_t format)
{
    Note("ReadPicture", {Ptr(record), Ptr(buffer), format});
    return gW.Truth(80);
}
U __cdecl StandWrite(void *record, void *buffer)
{
    Note("WritePicture", {Ptr(record), Ptr(buffer)});
    return gW.Truth(60);
}
// The game's heap is ours, so either side's containers can be freed by the other.
void *__cdecl GameNew(size_t size) { return ::operator new(size); }
void __cdecl GameDelete(void *block, size_t) { ::operator delete(block); }
void __cdecl GameDeleteUnsized(void *block) { ::operator delete(block); }

struct Stands {
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameDeleteUnsized{0x82540fu, shape::CodeOf(&GameDeleteUnsized)};
    shape::StandIn com{0x1ae18d, &GZCOM, &StandGZCOM};
};
struct PictureStands {
    shape::StandIn read{0xb70db0, &picture_record::ReadPicture, &StandRead};
    shape::StandIn write{0xb71120, &picture_record::WritePicture, &StandWrite};
};

void SetCells(drawfx::Cells &cells)
{
    cells.Set(kFrameworkCell, gW.Or(gW.framework, 6));
    cells.Set(kManagerCell, gW.Or(gW.manager, 8)); // an empty cell is filled from the framework
    cells.Set(kPersistCell, &gW.persist);
}

template <class Build, class Run>
std::pair<drawfx::Log, std::vector<std::string>> Side(Build &&build, Run &&run)
{
    auto side = drawfx::Side(build, run);
    std::vector<drawfx::Call> &calls = side.first;
    std::erase_if(calls, IsQuiet);
    return side;
}

void NoteResult(uint32_t result)
{
    Note("result", result & 0xff);
    Note("out", Ptr(gW.out));
}
void NoteRefs()
{
    for (const Fake *f : drawfx::gFakes) Note("refs", {f->id, uint32_t(f->refs)});
}

// ---- the class ----

enum Route { kOriginal, kOurs, kHooked };
const char *const kRouteNames[] = {"original", "ours", "hooked"};
constexpr unsigned kSlots = 12, kFaceSlots = 10;
constexpr uint32_t kLockAt = offsetof(cGZPersistResourceFactory, mLock);

struct Tables {
    hookedtable::HookedTable primary{Factory::kVTable, kSlots}, face{Factory::kFactoryVTable, kFaceSlots};
};
const Tables &HookedTables()
{
    static const Tables tables;
    return tables;
}

using Construct = void *(__thiscall *)(void *);

void BuildObject(difftest::Context &ctx, void *memory, Route route)
{
    std::memset(memory, 0x5e, sizeof(Factory));
    const auto constructor = route == kOurs
                                 ? reinterpret_cast<Construct>(const_cast<uint8_t *>(&cTSUIThumbnailFactory_Constructor))
                                 : ctx.Original<Construct>(0x7caa63);
    const void *const built = constructor(memory);
    const auto *const words = static_cast<const uint32_t *>(memory);
    const vtpair::Side side = route == kOurs ? vtpair::Side::Ours : vtpair::Side::Original;
    Note("constructed", {built == memory, vtpair::IsTableOf(words[0], side, Factory::kVTable),
                         vtpair::IsTableOf(words[4], side, Factory::kFactoryVTable), words[1], words[5]});
    if (route == kHooked) {
        const uint32_t tables[] = {HookedTables().primary.Word(), HookedTables().face.Word()};
        std::memcpy(memory, &tables[0], 4);
        std::memcpy(static_cast<uint8_t *>(memory) + 16, &tables[1], 4);
    }
}

// Slot `slot` of the face at `face` of `object`.
template <class R = U, class... Args> R CallSlot(void *object, uint32_t face, int slot, Args... args)
{
    void *const self = static_cast<uint8_t *>(object) + face;
    using Fn = R(__thiscall *)(void *, Args...);
    return (*static_cast<Fn *const *>(self))[slot](self, args...);
}

// `call` makes the call and notes what it answered; every route's log must be the original's.
template <class Call> void CompareRoutes(difftest::Context &ctx, const char *name, Call call, uint32_t seeds)
{
    Stands stands;
    PictureStands pictures;
    const auto side = [&](Route route, uint32_t seed) {
        drawfx::Cells cells;
        return Side(
            [&] {
                BuildWorld(seed);
                SetCells(cells);
                BuildObject(ctx, gW.object, route);
                gW.factory()->mRefCount = 5;
                CallSlot(gW.object, 16, 6, gW.Or(gW.context[0], 20)); // SetContext
                std::memcpy(&gW.lockTable, gW.object + kLockAt, 4);
                gW.lock.Embed(gW.object + kLockAt);
            },
            [&] {
                call();
                uint32_t words[6];
                std::memcpy(words, gW.object, sizeof(words));
                Note("object", {words[1], Ptr(words[5])});
                std::memcpy(gW.object + kLockAt, &gW.lockTable, 4);
                CallSlot(gW.object, 0, 7, 0u); // the destructor
                NoteRefs();
            });
    };
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        const auto original = side(kOriginal, seed);
        if (!original.second.empty()) ctx.Fail("%s seed %u: original side: %s", name, seed, original.second[0].c_str());
        for (const Route route : {kOurs, kHooked}) {
            const auto replaced = side(route, seed);
            if (!drawfx::Same(ctx, original.first, replaced.first, name, seed, replaced.second)) {
                ctx.Fail("%s: the %s route", name, kRouteNames[route]);
                return;
            }
        }
    }
}

uint32_t Iid()
{
    static const uint32_t iids[] = {1u, Factory::kIdFactory, cITSUIThumbnailFactory::kIid, Factory::kIdResourceIface, kOtherIid};
    return gW.Of(iids);
}

} // namespace

// ---- cTSUIThumbnailFactory ----

// The constructor, the destructor (0x7caaa0), and the deleting destructor (0x7caae3) in slot 7 and through Release.
DIFF_TEST(ThumbnailFactory_Lifetime, 0x7caa63)
{
    Stands stands;
    const auto side = [&](Route route, uint32_t seed) {
        return Side([&] { BuildWorld(seed); }, [&] {
            void *const block = ::operator new(sizeof(Factory));
            drawfx::AddRange(block, sizeof(Factory), 0x73000000);
            BuildObject(ctx, block, route);
            CallSlot(block, 16, 6, gW.Or(gW.context[0], 20));
            const uint32_t flags = gW.Below(4);
            const uint32_t how = gW.Below(3);
            shape::DeleteRecorder deletes;
            void *returned = nullptr;
            uint32_t released = 0;
            static_cast<Factory *>(block)->mRefCount = 1;
            deletes.Begin();
            if (how == 0) { // the destructor itself, as the subclasses' call it
                using Destruct = void(__thiscall *)(void *);
                if (route == kOriginal) ctx.Original<Destruct>(0x7caaa0)(block);
                else if (route == kOurs) static_cast<Factory *>(block)->Factory::~Factory();
                else reinterpret_cast<Destruct>(hookedtable::HookAt(0x7caaa0)->replacement)(block);
            } else if (how == 1) {
                returned = CallSlot<void *>(block, 0, 7, flags);
            } else {
                released = CallSlot(block, 16, 2);
            }
            deletes.End();
            Note("deleted", {how, returned == block, released, uint32_t(deletes.Count())});
            // The lock's block goes first, then the object when it is deleted.
            for (int i = 0; i < deletes.Count(); ++i) Note("block", {deletes.At(i).block == block, deletes.At(i).size});
            NoteRefs();
            const bool kept = how == 0 || (how == 1 && (flags & 1) == 0);
            deletes.Release();
            if (kept) ::operator delete(block);
        });
    };
    for (uint32_t seed = 0; seed < 120; ++seed) {
        const auto original = side(kOriginal, seed);
        for (const Route route : {kOurs, kHooked}) {
            const auto replaced = side(route, seed);
            if (!drawfx::Same(ctx, original.first, replaced.first, "Lifetime", seed, replaced.second)) return;
        }
    }
}

DIFF_TEST(ThumbnailFactory_QueryInterface, 0x7cac8b)
{
    CompareRoutes(ctx, "QueryInterface", [] {
        const uint32_t face = gW.Below(2) * 16;
        void **const out = gW.Chance(90) ? &gW.out : nullptr;
        NoteResult(CallSlot(gW.object, face, 0, Iid(), out));
        Note("AddRef", CallSlot(gW.object, face, 1));
        Note("Release", CallSlot(gW.object, face, 2));
    }, 100);
}

DIFF_TEST(ThumbnailFactory_CreateInstance, 0x7cab15)
{
    CompareRoutes(ctx, "CreateInstance", [] {
        if (gW.Chance(10)) gW.record.faceCount = 0; // no serial record
        NoteResult(CallSlot(gW.object, 0, 3, &gW.record, Iid(), &gW.out, gW.args(), gW.args()));
    }, 500);
}

DIFF_TEST(ThumbnailFactory_WriteRecord, 0x7cacd5)
{
    CompareRoutes(ctx, "WriteRecord", [] {
        if (gW.Chance(8)) *GameAddress<uint32_t>(kPersistCell) = *GameAddress<uint32_t>(kFrameworkCell) = 0;
        NoteResult(CallSlot(gW.object, 0, 11, &gW.unknown, &gW.serial));
    }, 300);
}

// The slots with bodies too small or too widely shared to hook (docs/subsystems/ui-game.md).
DIFF_TEST(ThumbnailFactory_SharedSlots, 0x7cab10)
{
    CompareRoutes(ctx, "SharedSlots", [] {
        NoteResult(CallSlot(gW.object, 0, 4, gW.args(), Iid(), &gW.out, gW.args(), gW.args())); // CreateInstanceByType
        NoteResult(CallSlot(gW.object, 0, 5, &gW.unknown, &gW.record));                         // Read
        NoteResult(CallSlot(gW.object, 0, 6, &gW.unknown, &gW.record));                         // Write
        NoteResult(CallSlot(gW.object, 0, 8, &gW.record, Iid(), &gW.out));                      // CreateInstance3
        NoteResult(CallSlot(gW.object, 0, 9, gW.args(), Iid(), &gW.out));                       // CreateResource
        NoteResult(CallSlot(gW.object, 0, 10, &gW.unknown, &gW.serial));                        // ReadRecord
        Note("resource factory", Ptr(CallSlot<void *>(gW.object, 16, 3)));
        NoteResult(CallSlot(gW.object, 16, 4)); // Init
        cGZPersistResourceKey key = gW.key;
        CallSlot(gW.object, 16, 7, &key);
        Note("key", {key.type, key.group, key.instance, key.resource});
        NoteResult(CallSlot(gW.object, 16, 8, gW.args(), &gW.unknown, gW.args(), gW.args(), Iid(), &gW.out));
        CallSlot(gW.object, 16, 6, gW.Or(gW.context[1], 20));      // SetContext
        if (gW.Chance(50)) NoteResult(CallSlot(gW.object, 16, 5)); // Shutdown
    }, 60);
}

// ---- picture_record ----

namespace {

template <class Fn, class Call>
void ComparePictures(difftest::Context &ctx, const char *name, uint32_t rva, Fn ours, Call call, uint32_t seeds)
{
    Stands stands;
    const auto side = [&](Fn fn, uint32_t seed) {
        drawfx::Cells cells;
        return Side(
            [&] {
                BuildWorld(seed);
                SetCells(cells);
            },
            [&] {
                call(fn, seed);
                NoteRefs();
            });
    };
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        const auto original = side(ctx.Original<Fn>(rva), seed);
        if (!original.second.empty()) ctx.Fail("%s seed %u: original side: %s", name, seed, original.second[0].c_str());
        const auto replaced = side(ours, seed);
        if (!drawfx::Same(ctx, original.first, replaced.first, name, seed, replaced.second)) return;
    }
}

constexpr uint32_t kMaxSegmentData = 0xfff9;
constexpr uint32_t kFullSeeds = 5;
const uint32_t kRunLengths[] = {1, 1, 1, 1, 2, 2, 3, 0x7e, 0x7f, 0x80, 0x81, 0x82, 0x83, 0x101, 0x102, 0x103, 0x104, 700};

void MakePixels(uint32_t seed)
{
    static const uint32_t formats[] = {9, 9, 9, 7, 7, 8};
    gW.format = gW.Of(formats);
    gW.width = gW.Below(12) == 0 ? 0 : 1 + gW.Below(70);
    gW.height = 1 + gW.Below(24);
    // The first seeds: one row whose packed alpha (plain blocks of 0x81 bytes for 0x80) is just less than a full segment, a
    // full one and just more.
    const bool full = seed < kFullSeeds;
    if (full) gW.format = 9, gW.width = kMaxSegmentData / 0x81 * 0x80 + kMaxSegmentData % 0x81 - 4 + seed, gW.height = 1;
    if (seed == kFullSeeds) gW.format = 7, gW.width = 300, gW.height = 460; // more than two segments
    const uint32_t size = gW.format == 7 ? 2 : 4;
    gW.stride = gW.width * size + (full ? 0 : 4 * gW.Below(3));
    gW.pixels.resize(size_t(gW.stride) * gW.height + 1); // one more, so data() is never null
    for (uint8_t &b : gW.pixels) b = static_cast<uint8_t>(gW.args());
    const bool noise = seed == kFullSeeds || gW.Chance(20);
    uint32_t left = 0, alpha = gW.Below(3);
    for (uint32_t y = 0; y < gW.height; ++y) {
        for (uint32_t x = 0; x < gW.width; ++x) {
            if (full) alpha = x;
            else if (noise) alpha = gW.args();
            else if (left == 0) left = gW.Of(kRunLengths), alpha = gW.args();
            if (left != 0) --left;
            uint8_t &top = gW.pixels[size_t(y) * gW.stride + x * size + size - 1];
            top = size == 4 ? static_cast<uint8_t>(alpha) : static_cast<uint8_t>(alpha << 4 | (top & 0xf));
        }
    }
}

// A JPEG file, or bytes that make the search for its first application segment stop somewhere odd.
void MakeJpeg()
{
    std::vector<uint8_t> &j = gW.jpeg;
    j.clear();
    switch (gW.Below(4)) {
    case 0:
    case 1: {
        const uint32_t length = 2 + gW.Below(20);
        j = {0xff, 0xd8, 0xff, 0xe0, 0, uint8_t(length)};
        for (uint32_t i = gW.Below(40) + length; i != 0; --i) j.push_back(uint8_t(gW.args()));
        break;
    }
    case 2:
        j = {0xff, 0xd8, 0xff, 0xdb};
        for (uint32_t i = gW.Below(10); i != 0; --i) j.push_back(uint8_t(gW.Below(0xff)));
        if (gW.Chance(70)) j.insert(j.end(), {0xff, 0xe0});
        for (uint32_t i = gW.Below(4); i != 0; --i) j.push_back(0);
        break;
    default: {
        static const uint8_t few[] = {0xff, 0xff, 0xe0, 0xe0, 0xd8, 0, 0, 3};
        for (uint32_t i = 1 + gW.Below(12); i != 0; --i) j.push_back(gW.Of(few));
    }
    }
}

// At least `count` alpha bytes in blocks of every length.
std::vector<uint8_t> PackSome(uint32_t count)
{
    static const uint8_t counts[] = {0, 1, 2, 0x7f, 0x7e, 0xff, 0xfe, 0x80, 0x81};
    std::vector<uint8_t> packed;
    for (uint32_t made = 0; made < count || packed.empty();) {
        const uint8_t block = gW.Chance(50) ? gW.Of(counts) : uint8_t(gW.args());
        packed.push_back(block);
        const uint32_t bytes = block < 0x80 ? block + 1u : 1u;
        for (uint32_t i = 0; i < bytes; ++i) packed.push_back(uint8_t(gW.args()));
        made += block < 0x80 ? block + 1u : 0x101u - block;
    }
    return packed;
}

void AddSegment(uint32_t length, const char *tag, const uint8_t *data, uint32_t count)
{
    std::vector<uint8_t> &f = gW.file;
    f.insert(f.end(), {0xff, 0xe0, uint8_t(length >> 8), uint8_t(length)});
    f.insert(f.end(), tag, tag + 4);
    f.insert(f.end(), data, data + count);
}

// The record of a picture: its alpha in one segment or several, among other programs' segments, then the next marker.
void MakeFile()
{
    std::vector<uint8_t> &f = gW.file;
    f.assign({0xff, gW.Chance(94) ? uint8_t(0xd8) : uint8_t(0xd9)});
    const std::vector<uint8_t> packed = PackSome(gW.width * gW.height);
    const uint8_t other[24] = {1, 2, 3, 0xff, 0xe0, 5};
    for (uint32_t at = 0; at < packed.size();) {
        if (gW.Chance(30)) {
            const uint32_t count = gW.Below(20);
            AddSegment(count + 6, gW.Chance(50) ? "JFIF" : "ALFa", other, count);
        }
        if (gW.Chance(10)) AddSegment(6, "ALFA", nullptr, 0); // no data
        const uint32_t left = static_cast<uint32_t>(packed.size()) - at;
        const uint32_t count = (std::min)(gW.Chance(50) ? left : 1 + gW.Below(left), kMaxSegmentData);
        AddSegment(count + 6, "ALFA", packed.data() + at, count);
        at += count;
    }
    if (gW.Chance(10)) AddSegment(2 + gW.Below(4), "ALFA", nullptr, 0); // shorter than its own header: read on from inside it
    f.insert(f.end(), {0xff, 0xdb, 9, 9, 9, 9, 9, 9, 9, 9});
    if (gW.Chance(25)) f.resize(gW.Below(static_cast<uint32_t>(f.size())));
}

cIGZPersistDBSerialRecord *SerialRecord() { return reinterpret_cast<cIGZPersistDBSerialRecord *>(&gW.serial); }
cIGZBuffer *Buffer() { return reinterpret_cast<cIGZBuffer *>(&gW.buffer); }

} // namespace

DIFF_TEST(ThumbnailFactory_FindGimexFactory, 0xb71780)
{
    using Fn = bool(__cdecl *)(void **);
    ComparePictures(ctx, "FindGimexFactory", 0xb71780, Fn(&picture_record::FindGimexFactory),
                    [](Fn fn, uint32_t seed) {
                        if (seed % 3 == 0) // a factory comes with either answer: the answer decides
                            gW.manager.On(22, [](Fake &, const uint32_t *a) {
                                Give(a[1], gW.imageFactory);
                                return gW.Truth(50);
                            });
                        NoteResult(fn(&gW.out));
                    }, 200);
}

DIFF_TEST(ThumbnailFactory_WritePicture, 0xb71120)
{
    using Fn = bool(__cdecl *)(cIGZPersistDBSerialRecord *, cIGZBuffer *);
    ComparePictures(ctx, "WritePicture", 0xb71120, Fn(&picture_record::WritePicture), [](Fn fn, uint32_t seed) {
        MakePixels(seed);
        MakeJpeg();
        NoteResult(fn(SerialRecord(), Buffer()));
        Note("pixels", Hash(gW.pixels.data(), gW.pixels.size()));
    }, 1500);
}

DIFF_TEST(ThumbnailFactory_ReadPicture, 0xb70db0)
{
    using Fn = bool(__cdecl *)(cIGZPersistDBSerialRecord *, cIGZBuffer *, uint32_t);
    ComparePictures(ctx, "ReadPicture", 0xb70db0, Fn(&picture_record::ReadPicture), [](Fn fn, uint32_t seed) {
        MakePixels(seed);
        MakeFile();
        NoteResult(fn(SerialRecord(), Buffer(), gW.Chance(50) ? 9u : 7u));
        Note("pixels", Hash(gW.pixels.data(), gW.pixels.size()));
    }, 1500);
}

// What WritePicture stores, ReadPicture gives back: the alpha of every pixel (ours alone; both match the original above).
DIFF_TEST(ThumbnailFactory_PictureRoundTrip, 0xb71120)
{
    Stands stands;
    for (uint32_t seed = 0; seed < 200; ++seed) {
        drawfx::Cells cells;
        Side([&] { BuildWorld(seed); }, [&] {
            cells.Set(kFrameworkCell, nullptr);
            MakePixels(seed);
            gW.jpeg = {0xff, 0xd8, 0xff, 0xe0, 0, 8, 'J', 'F', 'I', 'F', 1, 2, 0xff, 0xdb, 0, 0, 0, 0, 0, 0};
            gW.com.On(3, [](Fake &, const uint32_t *a) { return Give(a[2], gW.gimex), 1u; });
            gW.buffer.On(6, [](Fake &, const uint32_t *) { return 1u; });
            gW.gimex.On(15, [](Fake &, const uint32_t *) { return 1u; });
            gW.gimex.On(19, [](Fake &, const uint32_t *a) {
                auto *const target = reinterpret_cast<cIGZPersistDBSerialRecord *>(uintptr_t(a[0]));
                return uint32_t(target->SetFieldVoid(gW.jpeg.data(), static_cast<uint32_t>(gW.jpeg.size())));
            });
            picture_record::WritePicture(SerialRecord(), Buffer());
            const std::vector<uint8_t> before = gW.pixels;
            const uint32_t size = gW.format == 7 ? 2 : 4;
            const bool hasAlpha = gW.format != 8 && gW.width != 0;
            for (uint32_t i = 0; hasAlpha && i < gW.width * gW.height; ++i) {
                uint8_t &top = gW.pixels[size_t(i / gW.width) * gW.stride + i % gW.width * size + size - 1];
                top = size == 4 ? uint8_t(0x5a) : uint8_t(top & 0xf);
            }
            ++ctx.cases;
            if (hasAlpha && !picture_record::ReadPicture(SerialRecord(), Buffer(), gW.format)) ctx.Fail("seed %u: not read", seed);
            if (gW.pixels != before) ctx.Fail("seed %u: the pixels came back different", seed);
        });
    }
}

namespace {

// The packers' own functions run on states of ours; the members' containers have one layout on both sides.
struct PackerState {
    std::vector<char> packed;
    uint32_t plain, run;
    uint8_t value;
};
PackerState RandomPacker(std::mt19937 &rng)
{
    PackerState s;
    for (uint32_t i = rng() % 200; i != 0; --i) s.packed.push_back(char(rng()));
    s.plain = s.packed.empty() || rng() % 3 == 0 ? 0 : rng() % std::min<size_t>(s.packed.size(), 0x81);
    s.run = kRunLengths[rng() % std::size(kRunLengths)] - rng() % 2;
    s.value = uint8_t(rng());
    return s;
}

void ComparePacker(difftest::Context &ctx, const char *name, uint32_t rva, void (picture_record::cAlphaPacker::*ours)())
{
    Stands stands;
    std::mt19937 rng(rva);
    for (uint32_t i = 0; i < 3000; ++i) {
        const PackerState s = RandomPacker(rng);
        picture_record::cAlphaPacker packers[2];
        for (picture_record::cAlphaPacker &p : packers) {
            p.mPacked = s.packed;
            p.mPlainCount = s.plain;
            p.mRunLength = s.run;
            p.mRunValue = s.value;
        }
        ctx.Original<void(__thiscall *)(void *)>(rva)(&packers[0]);
        (packers[1].*ours)();
        ++ctx.cases;
        if (packers[0].mPacked != packers[1].mPacked || packers[0].mPlainCount != packers[1].mPlainCount ||
            packers[0].mRunLength != packers[1].mRunLength || packers[0].mRunValue != packers[1].mRunValue) {
            ctx.Fail("%s case %u: packed %zu bytes, %zu ours; run %u, %u ours", name, i, packers[0].mPacked.size(),
                     packers[1].mPacked.size(), packers[0].mRunLength, packers[1].mRunLength);
            return;
        }
    }
}

} // namespace

DIFF_TEST(ThumbnailFactory_AlphaPackerFinish, 0xb70a90)
{
    ComparePacker(ctx, "Finish", 0xb70a90, &picture_record::cAlphaPacker::Finish);
}

DIFF_TEST(ThumbnailFactory_AlphaPackerFlushRun, 0xb70af0)
{
    ComparePacker(ctx, "FlushRun", 0xb70af0, &picture_record::cAlphaPacker::FlushRun);
}

DIFF_TEST(ThumbnailFactory_AlphaUnpackerStartBlock, 0xb70bf0)
{
    for (uint32_t i = 0; i < 256; ++i) {
        char packed[300] = {};
        packed[1] = char(i);
        packed[2] = char(i * 7 + 1);
        picture_record::cAlphaUnpacker original(packed + 1), ours(packed + 1);
        const uint8_t a = ctx.Original<uint8_t(__thiscall *)(void *)>(0xb70bf0)(&original), b = ours.StartBlock();
        ++ctx.cases;
        if (a != b || original.mCurrent != ours.mCurrent || original.mNextBlock != ours.mNextBlock ||
            original.mRemaining != ours.mRemaining || original.mStep != ours.mStep)
            ctx.Fail("count byte %u: %u, next %td, remaining %u | ours %u, %td, %u", i, a, original.mNextBlock - packed,
                     original.mRemaining, b, ours.mNextBlock - packed, ours.mRemaining);
    }
}
