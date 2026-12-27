#pragma once
// The world a playing piece of music needs (tests/audio_music_instance.cpp, audio_music_workers.cpp): the framework, the
// resource manager (cached or not), the settings (each value there or not), the sound manager (0x10cc648), the renderer, the
// TS globals down to the object's string owner, an event with its message, two playlists; as recording fakes. What they
// answer comes from gRng, which the test seeds alike on both sides.
#include "audio_music_fixture.h"
#include "code_patch.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "gz/cGZAny.h"
#include "gz/cIGZPropertySet.h"
#include "rz/ServiceGetters.h"
#include "ts/cTSString.h"

#include <cstdint>
#include <cstring>
#include <iterator>
#include <random>
#include <type_traits>

namespace musicworld {

using musicfx::Bits;
using musicfx::Blob;
using musicfx::EvText;
using musicfx::Text;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;

enum : unsigned {
    kFramework, kResources, kSettings, kResource, kSoundManager, kRenderer, kGlobals, kObjects, kObject, kInfo, kOwner,
    kEvent, kMessage, kPlaylistA, kPlaylistB,
    kOthers, // a test's own from here
};
inline std::mt19937 gRng;     // reseeded per call: what the fakes answer
inline uint32_t gNextSound;   // the sound manager's next id
inline uint32_t gEventSound;  // the finished sound told
inline bool gHasRenderer, gHasResources, gHasSettings;
inline bool gOurs;
inline difftest::Context *gCtx;
inline void (*gWatch)(); // logs what the test's objects look like when the sound manager is asked (slots 27, 30, 42, 50) or the renderer lets go of a handler

inline const char *const kNames[] = {"Rock", "", "A long name of a kind of music", "Neighborhood"};
inline const char *const kFilters[] = {"hipass=5000", "HIPASS=0x20", "hipass", "lowpass=3", "", " hipass=7", "hipass = 12",
                                "hipass=", "hipassage=9=8", "hipas=4"};

// ---- the fakes' answers ----
inline uint32_t HandOut(uint32_t out, Obj &obj)
{
    ++obj.refs;
    *static_cast<void **>(reinterpret_cast<void *>(uintptr_t(out))) = &obj;
    return 1;
}
inline uint32_t GetSystemService(Obj *, uint32_t *a) { return gHasResources ? HandOut(a[2], F(kResources)) : 0x100u; }
inline uint32_t GetResource(Obj *, uint32_t *a)
{
    const auto *key = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    for (int i = 0; i < 4; ++i) Ev(key[i]);
    if (!gHasSettings) return 0x100;
    return gRng() % 8 ? HandOut(a[2], F(kSettings)) : 1; // found, but nothing given out
}
inline uint32_t SettingsQuery(Obj *, uint32_t *a) { return gRng() % 4 ? HandOut(a[1], F(kResource)) : 0x100u; }
inline uint32_t GetKey(Obj *, uint32_t *a)
{
    auto *const key = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    for (uint32_t i = 0; i < 4; ++i) key[i] = 0x1000 + i;
    return a[0];
}
inline uint32_t ForgetResource(Obj *, uint32_t *a)
{
    for (int i = 0; i < 4; ++i) Ev(reinterpret_cast<const uint32_t *>(uintptr_t(a[0]))[i]);
    return 1;
}
inline uint32_t GetPropertyValue(Obj *, uint32_t *a)
{
    const char *const name = reinterpret_cast<const GZServiceString *>(uintptr_t(a[0]))->c_str();
    EvText(name);
    auto *const value = reinterpret_cast<uint32_t *>(uintptr_t(a[1])); // an Any: its table, its value
    Ev(value[1]);
    const uint32_t type = (*reinterpret_cast<uint32_t(__thiscall ***)(void *)>(value))[4](value);
    Ev(type);
    const uint32_t r = gRng();
    if (r % 4 == 0) {
        value[1] = 0x77; // not found: what was written is not used
        return 0x100;
    }
    const bool isFloat = std::strstr(name, "volume") || std::strstr(name, "distance") || std::strstr(name, "pause");
    value[1] = isFloat ? Bits(float(r >> 4 & 0xfff) / 32.0f) : (r >> 4) % 5 ? (r >> 8) % 3000 : 0;
    return 1;
}
inline float __fastcall SoundCompletionTime(Obj *, void *, uint32_t sound)
{
    Ev(0x39);
    Ev(sound);
    return gRng() % 6 ? float(gRng() % 100000) / 9973.0f : 0.0f;
}
inline uint32_t NewInstanceId(Obj *, uint32_t *) { return gRng() % 10 ? ++gNextSound : 0; }
inline uint32_t StartSound(Obj *, uint32_t *a)
{
    musicfx::DumpEvent(svcfx::gEv, reinterpret_cast<cITSAudioEvent *>(uintptr_t(a[3])));
    return 0;
}
template <unsigned Arg> uint32_t LogByte(Obj *, uint32_t *a) // a bool: the sound manager's slots 26, 27 and 42 read its byte
{
    Ev(a[Arg] & 0xff);
    return 0;
}
inline uint32_t Watch(Obj *, uint32_t *)
{
    if (gWatch) gWatch();
    return 0;
}
inline uint32_t StopSound(Obj *sound, uint32_t *a)
{
    Watch(sound, a);
    return LogByte<1>(sound, a);
}
inline uint32_t FadeSound(Obj *sound, uint32_t *a)
{
    Watch(sound, a);
    return LogByte<3>(sound, a);
}
inline uint32_t LogVec(Obj *, uint32_t *a)
{
    for (int i = 0; i < 3; ++i) Ev(reinterpret_cast<const uint32_t *>(uintptr_t(a[1]))[i]);
    return 0;
}
inline uint32_t ObjectTable(Obj *, uint32_t *) { return gRng() % 6 ? P(&F(kObjects)) : 0; }
inline uint32_t FindObject(Obj *, uint32_t *) { return gRng() % 5 ? P(&F(kObject)) : 0; }
inline uint32_t ObjectInfo(Obj *, uint32_t *) { return gRng() % 5 ? P(&F(kInfo)) : 0; }
inline uint32_t FinishedSound(Obj *, uint32_t *) { return gEventSound; }
inline uint32_t EventId(Obj *, uint32_t *) { return gRng() % 4 ? 0x0bb6649b : 0x0bb6649a; }
inline uint32_t SoundCount(Obj *, uint32_t *) { return gRng() % 5 ? 3 : 0; }

inline void *__cdecl StandRenderer() { return gHasRenderer ? &F(kRenderer) : nullptr; }
inline cTSString *__fastcall StandText(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group, uint32_t flags, uint32_t type)
{
    for (uint32_t w : {0x1d0df0u, table & 0xffff, entry & 0xffff, group, flags & 0xff, type}) Ev(w);
    self->ConstructEmpty();
    self->mString.FromChar(kFilters[gRng() % std::size(kFilters)]);
    return self;
}

inline void SetWorld(uint32_t r)
{
    gHasRenderer = r % 5 != 0;
    gHasResources = r / 5 % 8 != 0;
    gHasSettings = r / 40 % 5 != 0;
}

inline void BuildFakes(uint32_t seed)
{
    svcfx::ResetAll();
    SetWorld(seed);
    F(kFramework).Set(5, "ddx", 0, &GetSystemService); // the holder is a local
    F(kResources).Set(3, "xdxdd", 0, &GetResource);    // the key by its words; the holder is a local
    F(kResources).Set(10, "x", 0, &ForgetResource);    // the key by its words
    F(kSettings).Set(0, "dx", 0, &SettingsQuery);      // the holder is a local
    F(kSettings).Set(9, "xx", 0, &GetPropertyValue);   // the key by its text, the value by its words
    F(kResource).Set(3, "x", 0, &GetKey);              // the returned key's place
    F(kSoundManager).Set(38, 0, 0, &NewInstanceId);
    F(kSoundManager).Set(22, "dddx", 0, &StartSound);  // the event by its content
    F(kSoundManager).Set(23, "dp");
    F(kSoundManager).Set(26, "dddx", 0, &LogByte<3>);
    F(kSoundManager).Set(27, "dx", 0, &StopSound);
    F(kSoundManager).Set(30, "ddd", 0, &Watch);
    F(kSoundManager).Set(34, "dp", 0, &LogVec);
    F(kSoundManager).Set(35, "dp", 0, &LogVec);
    F(kSoundManager).Set(36, "ddd");
    F(kSoundManager).Set(42, "dddx", 0, &FadeSound);
    F(kSoundManager).Set(50, "ddd", 0, &Watch);
    F(kSoundManager).table[39] = reinterpret_cast<void *>(&SoundCompletionTime);
    F(kRenderer).Set(15, "p");
    F(kRenderer).Set(16, "p", 0, &Watch);
    F(kGlobals).Set(26, 0, 0, &ObjectTable);
    F(kObjects).Set(29, "d", 0, &FindObject);
    F(kObject).Set(61, 0, 0, &ObjectInfo);
    F(kInfo).Set(18, 0, &F(kOwner));
    F(kOwner).Set(11, 0, 0x7f001234);
    F(kEvent).Set(4, 0, 0, &EventId);
    F(kEvent).Set(6, 0, &F(kMessage));
    F(kMessage).Set(9, 0, 0, &FinishedSound);
    for (unsigned i : {kPlaylistA, kPlaylistB}) F(i).Set(10, 0, 0, &SoundCount);
    *GameAddress<void *>(0x10c9378) = &F(kFramework);
    *GameAddress<void *>(0x10f51a8) = seed % 3 ? &F(kResources) : nullptr;
    *GameAddress<void *>(0x10cc648) = &F(kSoundManager);
    *GameAddress<void *>(0x10cc288) = &F(kGlobals);
}

// One call: the original's function at Rva or ours.
template <uint32_t Rva, class C, class R, class... A> R Call(C *self, R (C::*ours)(A...), std::type_identity_t<A>... a)
{
    if (gOurs) return (self->*ours)(a...);
    return gCtx->Original<R(__thiscall *)(void *, A...)>(Rva)(self, a...);
}
template <class R, class... A> R Slot(void *face, unsigned slot, A... a)
{
    return reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot])(face, a...);
}

// The cells and the code the world stands in for, for a test's length.
struct Scope {
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    musicfx::GameHeap heap;
    musicfx::ReportLog reports;
    shape::CodePatch eventNew{0x210087, reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&cTSAudioEvent::operator new))};
    shape::CodePatch eventCtor{0x20ff24, shape::CodeOf(&cTSAudioEventAdapters::Construct)};
    shape::StandIn renderer{0x9c5b7e, &GetCachedSoundProbe, &StandRenderer};
    shape::StandIn text{0x1d0df0,
                        static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint8_t, uint32_t)>(&cTSString::Construct),
                        &StandText};
    explicit Scope(difftest::Context &ctx)
    {
        for (uint32_t cell : {0x10c9378u, 0x10f51a8u, 0x10cc648u, 0x10cc288u, cTSAudioEvent::kPool, cTSAudioEvent::kPool + 4,
                              cTSAudioEvent::kPool + 8, cTSAudioEvent::kPoolLock})
            globals.SetWord(cell, 0);
        gCtx = &ctx;
    }
};

} // namespace musicworld
