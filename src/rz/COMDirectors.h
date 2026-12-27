#pragma once
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZMessageTarget2.h"
#include "rz/COMDirectorData.h"
#include "rz/RZCOMDllDirectorShape.h"
#include "rz/StaticGetters.h"

#include <cstddef>
#include <cstdint>
#include <new>
#include <set>
#include "rz/MessageIdSet.h"
#include <unordered_map>
#include <vector>

// The COM directors (RVAs are 1.18.0.187).
//
// The engine is a set of statically linked "DLLs", each with a director derived from
// cRZCOMDllDirector (vtables 0xda265c / 0xda26a4). A director owns a map from class id to a
// factory (filled by AddCls in its constructor) and a list of the directors it depends on (filled
// by AddDirector). The base class is rz::cRZCOMDllDirector (rz/RZCOMDllDirectorShape.h); this
// file adds the 41 derived directors, which are described by data (COMDirectorData.cpp: for each director its
// vtables, its constructor's list of steps, the addresses of its function-local static and guard)
// and built by one generic constructor and one generic getter.
//
// A class's factory is our own function where we have the class (GetClassObject then runs no game code to make it), and
// the game's, by its address, where we don't yet: tools/gen_com_factories.py fills the table in. The id thunks of the
// original (`mov eax, id; ret`) are not called: their values are in the table.
namespace comdir {

static_assert(sizeof(ClassMap) == sizeof(HashIdSet), "ClassMap layout");

// The helpers the application director's constructor calls (cdecl, the director as the argument).
void AddTSSGHelper(rz::cRZCOMDllDirector *director);   // 0x140fe3
void AddEngineHelper(rz::cRZCOMDllDirector *director); // 0x140ff3
// 0x14107c (cdecl): OnStart(com) of the eleven engine directors, in the application director's order.
void StartEngineDirectors(cIGZCOM *com);

// 0x416530: whether the debug-hook word the Sim director checks is set (see COMDirectors.cpp).
bool SimProbe();

// 0x1408d0 (__cdecl, no arguments): the static initialiser of the MadCow director (a plain global at 0x10fff78, not a
// function-local static): builds it (our class, in place) and registers its destructor with atexit.
void InitMadCow();

// What a director registers for a class we haven't built, given the RVA of the game's factory: that factory, by its address,
// in a program with the game's image (UnbuiltFactoryHosted.cpp); one that names the missing class and makes nothing in a
// program without (standalone/unbuilt_factories.cpp, which such a program links in the other's place).
void *UnbuiltFactory(uint32_t gameRva);

// The getters of the function-local statics. `GetDirector(index)` is the getter of the director with that index
// (kDirectorSpecs order).
rz::cRZCOMDllDirector *GetDirector(unsigned index);

template <unsigned N> struct DirectorFns {
    // The getter: returns the director's static, built in place (rz::cCOMDirectorT<N>) on first use (thread-safe
    // statics protocol, like GetCOMDirector).
    static rz::cRZCOMDllDirector *Get();
    // What the getter registers with atexit: destroys the director's static.
    static void Destroy();
};

// How the getters register their exit handlers (atexit by default; the tests record instead): gRegisterExitHandler,
// shared with GetCOMDirector.

// ---------------------------------------------------------------------------------------------
// The audio director (cTSAudioCOMDirector, the 42nd). Unlike the 41 above it is bigger than a base
// director (0xa8 bytes: a third base, cIGZMessageTarget2, at +0x64), so it is a class of its own.
// Game vtables 0xda7d50 (+0), 0xda7d98 (+4, cIGZFrameWorkHooks), 0xda7dc8 (+0x64, cIGZMessageTarget2); ours are their
// pairs to the differential tests (tests/vt_pairs.cpp). The function-local static is built in place by our getter, so
// it carries our tables in game.

// The director's ten service references (zero after construction; each released, last first, when the director is
// destroyed: the original's destructor and constructor unwind release them after the id set and before the base).
struct AudioServiceRefs {
    static constexpr unsigned kCount = 10;
    static constexpr unsigned kSplashSound = 9; // the cIGZSnd playing the splash music, until the sound service takes it
    cIGZUnknown *refs[kCount] = {};

    AudioServiceRefs() = default;
    AudioServiceRefs(const AudioServiceRefs &) = delete;
    AudioServiceRefs &operator=(const AudioServiceRefs &) = delete;
    ~AudioServiceRefs();
    cIGZUnknown *&operator[](unsigned index) { return refs[index]; }
};

// `object` into a reference: counted, the one there before released.
void AssignRef(cIGZUnknown *&field, void *object);

class AudioDirector : public rz::cRZCOMDllDirector, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kVTable = 0xda7d50;
    static constexpr uint32_t kVTableAt4 = 0xda7d98;
    static constexpr uint32_t kVTableAt64 = 0xda7dc8;
    static constexpr uint32_t kId = 0x9c45c57e;
    static constexpr uint32_t kStaticRva = 0x10cc328; // the function-local static, then its guard
    static constexpr uint32_t kGuardRva = 0x10cc3d0;
    // Ours, the three faces' (tests/vt_pairs.cpp).
    static const void *OwnVTable();
    static const void *OwnHooksVTable();
    static const void *OwnMessageTargetVTable();

    // 0x20e164 (EH frame): the base, the fields, 57 AddCls, six AddDirector (Sound, HitMan, SndEa, Freshness, HitMp3,
    // Speex) and three message ids.
    AudioDirector();
    // Body 0x20e676 (the id set, the ten references from the last, the base); slot 16 (deleting) 0x20e790.
    ~AudioDirector() override;

    // The jumps 0x20f5e4 / 0x20e7b2 / 0x20f5f9 to the base's (the director face), shared by the three faces.
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override;
    uint32_t Release() override;
    // 0x20f022: `mov eax, id; ret`.
    uint32_t GetDirectorID() override { return kId; }
    // 0x20f454 (slot 4): see COMDirectors.cpp.
    bool OnStart(cIGZCOM *com) override;
    // The hooks face. 0x20f571 (slot 4): registers the director for its message ids (slot 5 of the message server, for
    // the cIGZMessageTarget2 face), then logs "TSAudio: Begin PreAppInit" and "End PreAppInit". Returns true.
    bool PreAppInit() override;
    // 0x20f555 (slot 7): unregisters them (slot 6).
    bool PostAppShutdown() override;
    // The message-target face. 0x20e7c7 (slot 3, EH frame): the message handler. Null message: false. Otherwise the
    // message is asked for cIGZMessage2 (slot 0, iid 0x65297976; the reference it gives is released on the way out) and,
    // when it answers, its type (slot 4) picks: 0xca (application init) creates the audio services into the ten
    // references, registers two cheats and hands reference 9 to the sound service, returning true; 0xcb (shutdown)
    // shuts the references down and clears them; 0xeded3807 applies the output mode and starts the
    // splash music. Anything else: false.
    bool DoMessage(void *message) override;

    // The splash music and the output mode: COMDirectorsAudioMusic.size.cpp.
    // 0x20f60e: the sound renderer restarted in the output mode of the sound manager's settings (DefaultOutputMode; stereo
    // when it has none or the name isn't one). Nothing without a renderer or the settings.
    static void ApplyDefaultOutputMode();
    // 0x20f028: files the sounds of each content directory's splash folder under the splash group, then plays the one named
    // "splash". True when it plays, or when the music is off in the settings.
    bool StartSplashMusic();
    // 0x20f805: plays the sound of a resource at the settings' music volume and keeps it, and its key, as the splash music.
    // False when there is no such resource or nothing to decode or play it.
    bool PlaySplashMusic(const cGZPersistResourceKey &key);

    AudioServiceRefs mRefs;                          // +0x68..+0x8c
    cGZPersistResourceKey mSplashMusicKey = {};      // +0x90: what PlaySplashMusic played last
    MessageIdSet mMessageIds;                  // +0xa0: ids 0xca, 0xcb, 0xeded3807 (the keys PreAppInit / PostAppShutdown walk)
};

static_assert(offsetof(AudioDirector, mRefs) == 0x68, "AudioDirector layout");
static_assert(offsetof(AudioDirector, mSplashMusicKey) == 0x90, "AudioDirector layout");
static_assert(offsetof(AudioDirector, mMessageIds) == 0xa0, "AudioDirector layout");
static_assert(sizeof(AudioDirector) == 0xa8, "AudioDirector layout");

// 0x20efaf (__cdecl, no arguments): the function-local static at 0x10cc328, built on first use (the
// thread-safe statics protocol; the exit handler destroys it).
AudioDirector *GetAudioDirector();

// Aligned uninitialized storage for lazily constructed director statics (standalone/owned_statics.cpp).
template <unsigned N> struct DirectorStorage {
    alignas(rz::cCOMDirectorT<N>) uint8_t bytes[sizeof(rz::cCOMDirectorT<N>)];
};
struct AudioDirectorStorage {
    alignas(AudioDirector) uint8_t bytes[sizeof(AudioDirector)];
};

// The old entry points (hooks; __thiscall as __fastcall, `this` the face of the slot): each runs our member with a
// qualified call. The hooks face's QueryInterface / AddRef / Release thunks are rz::cRZCOMDllDirectorAdapters'.
struct AudioDirectorAdapters {
    static AudioDirector *__fastcall Construct(void *memory, void *);                                  // 0x20e164
    static void __fastcall Destruct(cIGZCOMDirector *face, void *);                                     // 0x20e676
    static AudioDirector *__fastcall DeletingDestructor(cIGZCOMDirector *face, void *, uint32_t flags);  // 0x20e790
    static uint32_t __fastcall GetDirectorID(cIGZCOMDirector *face, void *);                            // 0x20f022
    static bool __fastcall OnStart(cIGZCOMDirector *face, void *, cIGZCOM *com);                        // 0x20f454
    static bool __fastcall PreAppInit(cIGZFrameWorkHooks *face, void *);                                // 0x20f571
    static bool __fastcall PostAppShutdown(cIGZFrameWorkHooks *face, void *);                           // 0x20f555
    static bool __fastcall TargetQueryInterface(cIGZMessageTarget2 *face, void *, uint32_t riid, void **out); // 0x20f5f1
    static uint32_t __fastcall TargetAddRef(cIGZMessageTarget2 *face, void *);                          // 0x20e7bf
    static uint32_t __fastcall TargetRelease(cIGZMessageTarget2 *face, void *);                         // 0x20f606
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);                  // 0x20e7c7
};

} // namespace comdir
