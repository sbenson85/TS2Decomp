#pragma once
// Shared fixture of the display configuration helpers' tests (lane 261217u: ts_config_targets_effects.cpp,
// ts_config_video_memory.cpp, ts_config_device_modes.cpp), over tests/drawfx_core.h: slot tables, the framework handing
// out the settings (both faces) and the other services, settings that answer by name, and the game's C runtime text
// functions, whose locale data the uninitialised image lacks.
//
// A setting is asked for with a property value (a vtable, then the value at +4): the fake notes its name, type and the
// default it holds, so a wrong default or type shows even where the setting exists, then writes the planted value, if any.
#include "code_patch.h"
#include "difftest.h"
#include "drawfx_core.h"
#include "sgfx.h"
#include "ts_services_fixture.h"

#include "gz/cIGZPropertySet.h" // GZServiceString
#include "rz/cRZString.h"

#include <array>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <new>
#include <random>
#include <string>

namespace configfx {

using drawfx::Fake;
using drawfx::Ret;
using drawfx::Slot;

template <size_t N> constexpr std::array<Slot, N> Table(std::initializer_list<std::pair<unsigned, Slot>> extra)
{
    std::array<Slot, N> t{};
    for (Slot &s : t) s = {0, Ret::Int, false, "", ""};
    t[0] = {2, Ret::Int, true, "QueryInterface", "ua"};
    t[1] = {0, Ret::Int, true, "AddRef", ""};
    t[2] = {0, Ret::Int, true, "Release", ""};
    for (const auto &[i, s] : extra) t[i] = s;
    return t;
}
template <size_t N> constexpr drawfx::Iface MakeIface(const char *name, const std::array<Slot, N> &slots)
{
    return {name, unsigned(N), slots.data(), false, drawfx::kTestTable};
}

inline constexpr auto kFrameworkSlots = Table<22>({{5, {3, Ret::Int, true, "GetSystemService", "uua"}},
                                                   {21, {0, Ret::Int, true, "CommandLine", ""}}});
inline constexpr drawfx::Iface kFramework = MakeIface("cIGZFrameWork", kFrameworkSlots);
// The settings as a property set keyed by name (cIGZPropertySetString).
inline constexpr auto kSettingsSlots = Table<10>({{3, {2, Ret::Int, true, "SetProperty", "aa"}},
                                                  {9, {2, Ret::Int, true, "GetPropertyValue", "aa"}}});
inline constexpr drawfx::Iface kSettings = MakeIface("cIGZPropertySetString", kSettingsSlots);
inline constexpr auto kUnknownSlots = Table<3>({});
inline constexpr drawfx::Iface kUnknown = MakeIface("cIGZUnknown", kUnknownSlots);

inline void *At(uint32_t word) { return reinterpret_cast<void *>(uintptr_t(word)); }
inline bool Chance(std::mt19937 &rng, unsigned of) { return rng() % of == 0; }

// Hands `held` out, counted.
inline uint32_t Answer(Fake &held, void *out)
{
    ++held.refs;
    *static_cast<void **>(out) = &held;
    return 1;
}

// The services the framework answers: (class id, interface id) to fake.
inline std::map<std::pair<uint32_t, uint32_t>, Fake *> gServices;
inline uint32_t GetSystemService(Fake &, const uint32_t *a)
{
    const auto found = gServices.find({a[0], a[1]});
    return found == gServices.end() ? 0 : Answer(*found->second, At(a[2]));
}

constexpr uint32_t kBooleanType = 0xcba908e1, kStringType = 0x0b8bea18;

inline void NoteKey(uint32_t key) { sgfx::NoteText("key", static_cast<const GZServiceString *>(At(key))->c_str()); }
inline uint32_t TypeOf(const void *value) // gz::Any's slot 4
{
    return reinterpret_cast<uint32_t(__thiscall *)(const void *)>((*static_cast<void *const *const *>(value))[4])(value);
}
// A property value's type and value (a string's text; a boolean is one byte, the rest of its word is not set).
inline void NoteValue(const char *label, uint32_t at)
{
    const void *const value = At(at);
    const uint32_t type = TypeOf(value);
    uint32_t word;
    std::memcpy(&word, static_cast<const uint8_t *>(value) + 4, 4);
    if (type == kStringType) {
        drawfx::Note(label, {type, uint32_t(word != 0)});
        if (word) sgfx::NoteText(label, static_cast<cIGZString *>(At(word))->ToChar());
    } else {
        drawfx::Note(label, {type, type == kBooleanType ? word & 0xff : word});
    }
}

// The planted settings; one that is missing here does not exist. A string setting's word is its cIGZString fake.
inline std::map<std::string, uint32_t> gSettings;
inline uint32_t GetPropertyValue(Fake &, const uint32_t *a)
{
    NoteKey(a[0]);
    NoteValue("default", a[1]);
    const auto found = gSettings.find(static_cast<const GZServiceString *>(At(a[0]))->c_str());
    if (found == gSettings.end()) return 0;
    auto *const value = static_cast<uint8_t *>(At(a[1]));
    const uint32_t type = TypeOf(value);
    if (type == kStringType) ++static_cast<Fake *>(At(found->second))->refs;
    std::memcpy(value + 4, &found->second, type == kBooleanType ? 1 : 4);
    return 1;
}
inline uint32_t SetProperty(Fake &, const uint32_t *a)
{
    NoteKey(a[0]);
    NoteValue("value", a[1]);
    return 1;
}
// Plants a setting with one of the values three times out of four.
inline void PlantSetting(std::mt19937 &rng, const char *name, std::initializer_list<uint32_t> values)
{
    const uint32_t value = values.begin()[rng() % values.size()];
    if (!Chance(rng, 4)) gSettings[name] = value;
}

inline void MakeFramework(Fake &framework, uint32_t id)
{
    framework.Reset<kFramework>(id);
    framework.On(5, &GetSystemService);
    gServices.clear();
    gSettings.clear();
}
inline void MakeSettings(Fake &settings, uint32_t id)
{
    settings.Reset<kSettings>(id);
    settings.On(9, &GetPropertyValue);
    settings.On(3, &SetProperty);
    gServices[{0x0ac1887e, 0x4bb0d269}] = &settings;
}

inline void NoteRefs(std::initializer_list<const Fake *> fakes)
{
    for (const Fake *f : fakes) drawfx::Note("refs", {f->id, uint32_t(f->refs)});
}

inline void *__cdecl GameNew(size_t n) { return ::operator new(n); }

// The game's framework is `framework`, and its allocator service and operator new work, for a scope.
struct GameScope {
    shape::CodePatch gameNew{GameAddress<void>(0x824632), shape::CodeOf(&GameNew)};
    svcfx::AllocatorScope allocator;
    shape::DeleteRecorder deletes; // routes the game's delete to ours
    void **const cell = GameAddress<void *>(0x10c9378);
    void *const before = *cell;
    explicit GameScope(Fake &framework) { *cell = &framework; }
    ~GameScope() { *cell = before; }
    GameScope(const GameScope &) = delete;
    GameScope &operator=(const GameScope &) = delete;
};

// The image's sscanf (0x242ec5) and cRZString::Sprintf (0x1ad6f7, and ours) read locale data its start-up sets.
struct TextScope {
    static int __cdecl Scan(const char *text, const char *format, ...)
    {
        va_list args;
        va_start(args, format);
        const int n = std::vsscanf(text, format, args);
        va_end(args);
        return n;
    }
    static cRZString *__cdecl Print(cRZString *self, const char *format, ...)
    {
        char text[512];
        va_list args;
        va_start(args, format);
        std::vsnprintf(text, sizeof(text), format, args);
        va_end(args);
        self->FromChar(text);
        return self;
    }
    shape::CodePatch scan{0x242ec5, shape::CodeOf(&Scan)};
    shape::StandIn print{0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &Print};
};

// An import of the game's, replaced for a scope (ours calls through the same slot: game/import_slots.h).
struct ImportPatch {
    void **slot;
    void *old;
    ImportPatch(uint32_t rva, const void *fake) : slot(GameAddress<void *>(rva)), old(*slot) { *slot = const_cast<void *>(fake); }
    ~ImportPatch() { *slot = old; }
    ImportPatch(const ImportPatch &) = delete;
    ImportPatch &operator=(const ImportPatch &) = delete;
};

} // namespace configfx
