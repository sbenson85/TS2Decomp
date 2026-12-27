// Differential tests of cDisplayList's start, stop, settings messages and log file (src/sg/cDisplayList.cpp).
//
//   Init 0xaa0fd0 (slot 15)       the material manager kept, the five switches registered with the settings service
//   Shutdown 0xaa2d10 (slot 16)   the material manager dropped, the registrations taken back
//   DoMessage 0xaa06c0            (the message target's face, +8) a switch's new value
//   OpenLog 0xaa07f0 (slot 34)    the log's stream and how many frames it covers
//
// Both sides run on the shared world's object (tests/sg_display_list_world.h) with recording fakes for the services.
// Compared: every call a fake takes with its arguments, the answer, and the whole object.
//
// The game uses the settings service in Init, and the message's standard face in DoMessage, without checking that it got
// one (ORIGINAL-BUG in the source): the fakes always answer both. OpenLog's stream is a stand-in for cRZOFStream's
// constructor, so no file is made; that class has tests of its own.
#include "fuzz_helpers.h"
#include "sg_display_list_world.h"
#include "vt_pairs.h"

#include "gz/cGZAny.h"
#include "rz/RZFileStreams.h"

namespace {

using svcfx::Ev;
using svcfx::F;
using svcfx::P;

constexpr unsigned kSettings = 12, kMaterials = 13, kMessage = 14;
constexpr uint32_t kObjectTag = 0x5d000000;
constexpr uint32_t kMaterialManagerCell = 0x10f8fcc;
constexpr uint32_t kFaceOffset = 8;

// The pointer a call was given to fill.
void *&Out(uint32_t argument) { return *static_cast<void **>(reinterpret_cast<void *>(uintptr_t(argument))); }

// The settings service, as the framework hands it out (counted); any other service is refused.
uint32_t SettingsService(svcfx::Obj *, uint32_t *args)
{
    if (args[0] != cDisplayList::kSettingsId || args[1] != cDisplayList::kSettingsIid) return 0;
    ++F(kSettings).refs;
    Out(args[2]) = &F(kSettings);
    return 1;
}
uint32_t NoService(svcfx::Obj *, uint32_t *) { return 0; }

void EvText(const char *text)
{
    const size_t length = std::strlen(text);
    Ev(static_cast<uint32_t>(length));
    for (size_t i = 0; i < length; ++i) Ev(static_cast<uint8_t>(text[i]));
}

// AddNotification(target, message, key, default): the key's text, and the default as the kind of value it is.
uint32_t AddNotification(svcfx::Obj *self, uint32_t *args)
{
    EvText(reinterpret_cast<const std::string *>(args[2])->c_str());
    const auto *const value = reinterpret_cast<const uint8_t *>(args[3]);
    Ev(vtpair::ToGame(shape::Word(value, 0)));
    Ev(value[4]);
    return self->value[0]; // whether the target was added; nobody asks
}

// The world with a settings service (or none) in the framework.
struct SettingsWorld : World {
    SettingsWorld(std::mt19937 &gen, bool settings) : World(gen)
    {
        F(kFramework).Set(5, "ddp", 0, settings ? &SettingsService : &NoService);
        F(kSettings).Set(4, "pdxx", 0, &AddNotification);
        F(kSettings).Set(6, "p", gen() % 2);
        cells.Set(kMaterialManagerCell, &F(kMaterials));
        svcfx::AddRange(gObject, kObjectSize, kObjectTag);
    }
};

Blob Seen()
{
    Blob seen = svcfx::gEv;
    svcfx::CaptureFakes(seen);
    Capture(seen);
    return seen;
}

using VoidFn = void(__thiscall *)(void *);

} // namespace

DIFF_TEST(sg_display_list_init, 0xaa0fd0)
{
    Fixture fixture;
    svcfx::AllocatorScope allocator; // the names are too long for a string's own buffer
    uint32_t registered = 0;
    for (const uint32_t seed : fuzz::Seeds(20)) {
        Blob seen[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 gen(seed);
            SettingsWorld world(gen, true);
            Fresh(side);
            Slot<VoidFn>(15)(gObject);
            if (side == 0) registered += Self()->mMaterialManager != nullptr && F(kSettings).refs == 1000;
            seen[side] = Seen();
        }
        if (!Same(ctx, seen[0], seen[1], "Init", seed)) return;
    }
    fuzz::RequireOccurred(ctx, "the material manager was kept and the settings let go", registered);
}

DIFF_TEST(sg_display_list_shutdown, 0xaa2d10)
{
    Fixture fixture;
    uint32_t with = 0, without = 0;
    for (const uint32_t seed : fuzz::Seeds(60)) {
        const unsigned kind = seed % 3; // settings, a framework without them, no framework
        Blob seen[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 gen(seed);
            SettingsWorld world(gen, kind == 0);
            if (kind == 2) {
                world.cells.SetWord(0x10c9378, 0);
                svcfx::detail::gDirectorVT[12] = reinterpret_cast<void *>(
                    static_cast<void *(__fastcall *)(void *, void *)>([](void *, void *) -> void * { return nullptr; }));
            }
            Fresh(side);
            Self()->mMaterialManager = reinterpret_cast<nGZSceneGraph::cIMaterialManager *>(&F(kMaterials));
            Slot<VoidFn>(16)(gObject);
            seen[side] = Seen();
        }
        ++(kind == 0 ? with : without);
        if (!Same(ctx, seen[0], seen[1], "Shutdown", seed)) return;
    }
    fuzz::RequireOccurred(ctx, "the settings were there", with);
    fuzz::RequireOccurred(ctx, "the settings were missing", without);
}

DIFF_TEST(sg_display_list_message, 0xaa06c0)
{
    using MessageFn = bool(__thiscall *)(void *, void *);
    Fixture fixture;
    MessageFn ours;
    {
        std::mt19937 gen(1);
        World world(gen);
        const cDisplayList object;
        ours = reinterpret_cast<MessageFn>(shape::VTableAt(const_cast<cDisplayList *>(&object), kFaceOffset)[3]);
    }
    const MessageFn call[2] = {ctx.Original<MessageFn>(0xaa06c0), ours};

    uint32_t changed[5] = {}, refused = 0, null = 0;
    for (const uint32_t seed : fuzz::Seeds(600)) {
        Blob seen[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 gen(seed);
            SettingsWorld world(gen, true);
            Fresh(side);
            for (uint8_t &on : Self()->mSwitches) on = static_cast<uint8_t>(gen());
            const auto before = std::to_array(Self()->mSwitches);

            // One of the five, a neighbour of one, or any message.
            const uint32_t which = gen() % 5, any = gen(), pick = gen() % 8;
            const uint32_t known = cDisplayList::kSwitchMessages[which];
            const uint32_t type = pick < 6 ? known : pick == 6 ? known + (any % 2 ? 1 : -1) : any;
            uint32_t value[2] = {gen(), gen()};
            value[1] = (value[1] & ~0xffu) | static_cast<uint8_t>(before[which] + 1 + gen() % 255);

            F(kMessage).Set(0, "dx", 1, [](svcfx::Obj *self, uint32_t *args) -> uint32_t {
                ++self->refs;
                Out(args[1]) = self;
                return 1;
            });
            F(kMessage).Set(13, "", fuzz::DirtyBool(gen() % 6 != 0, 13));
            F(kMessage).Set(4, "", type);
            F(kMessage).Set(15, "", gen() % 6 ? static_cast<const void *>(value) : nullptr);
            void *const message = gen() % 12 ? &F(kMessage) : nullptr;

            const bool handled = call[side](gObject + kFaceOffset, message);
            if (side == 0) {
                for (int i = 0; i < 5; ++i) changed[i] += Self()->mSwitches[i] != before[i];
                refused += message && !handled;
                null += !message;
            }
            seen[side] = Seen();
            seen[side].push_back(handled);
        }
        if (!Same(ctx, seen[0], seen[1], "DoMessage", seed)) return;
    }
    for (const uint32_t count : changed) fuzz::RequireOccurred(ctx, "each switch changed", count);
    fuzz::RequireOccurred(ctx, "a message was refused", refused);
    fuzz::RequireOccurred(ctx, "a null message", null);
}

namespace {

// The stream the stand-in constructor makes: a table that notes the references taken and dropped.
uint32_t __fastcall StreamAddRef(void *, void *)
{
    Ev(0x57e0001);
    return 1;
}
uint32_t __fastcall StreamRelease(void *, void *)
{
    Ev(0x57e0002);
    return 0;
}
void *gStreamTable[3] = {nullptr, reinterpret_cast<void *>(&StreamAddRef), reinterpret_cast<void *>(&StreamRelease)};
void *gStream;

void *__fastcall MakeStream(void *self, void *, const char *path, uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    EvText(path);
    for (const uint32_t argument : {a, b, c, d}) Ev(argument);
    *static_cast<void **>(self) = gStreamTable;
    return gStream = self;
}

} // namespace

DIFF_TEST(sg_display_list_open_log, 0xaa07f0)
{
    Fixture fixture;
    shape::StandIn constructor{0x1b4e80u, const_cast<uint8_t *>(&cRZOFStream_ConstructorFromChars), &MakeStream};
    static constexpr const char *kPaths[] = {"", "log.txt", "a longer path/display list.log"};
    uint32_t replaced = 0;
    for (const uint32_t seed : fuzz::Seeds(40)) {
        Blob seen[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 gen(seed);
            SettingsWorld world(gen, true);
            Fresh(side);
            const bool open = gen() % 2;
            if (open) {
                void *const old = &F(kMaterials); // a log opened before
                std::memcpy(gObject + offsetof(cDisplayList, mLog), &old, sizeof(old));
            }
            replaced += open;
            Slot<void(__thiscall *)(void *, const char *, uint32_t)>(34)(gObject, kPaths[gen() % 3], gen());
            void *&log = Out(P(gObject + offsetof(cDisplayList, mLog)));
            Ev(log == gStream);
            log = nullptr; // each side's own block
            ::operator delete(gStream);
            seen[side] = Seen();
        }
        if (!Same(ctx, seen[0], seen[1], "OpenLog", seed)) return;
    }
    fuzz::RequireOccurred(ctx, "an open log was replaced", replaced);
}
