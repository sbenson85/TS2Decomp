// Differential tests for cTSAudioMusicPlayingInstance and cTSAudioMusicManagerState (lane 261224b,
// src/audio/cTSAudioMusicPlayingInstance.h, src/audio/cTSAudioMusicManagerState.h).
//
// AudioMusicInstance_Run: a state (constructor 0x239c97) and up to four pieces of music (constructor 0x238d24), the
// original's against ours, through the same random calls. On one piece of music: Init (0x238ec4, with LoadSettings
// 0x239138), Shutdown (0x239b65), Play (0x238fa9, with PrepareSound 0x2398d5), Stop (0x239bae), Restart (0x239555), Pause
// (0x238f17), Resume (0x2395d0), Update (0x239c38), IsPlaying (0x238eef), the setters (0x239787, 0x23978f, 0x23974d,
// 0x239850, 0x239840, 0x239740, 0x2397a2, 0x239677, 0x23985a, 0x239757, 0x239707), HandleEvent (0x238e82) and QueryInterface
// on both faces (0x239105, thunk 0x239130). On the state: Add (0x239d16), RemoveByObjectId (0x23a394), the finds (0x23a166,
// 0x23a0db, 0x239d8d, 0x239eab, 0x239fc9), IsAnyPlaying (0x23a1f1), PauseAll (0x23a25e), ResumeAll (0x23a457), StopAll
// (0x23a2f4), UpdateAll (0x23a6a7), SetVolume (0x23a609), SetLowPass (0x23a57b), SetHighPass (0x23a4ed), Shutdown (0x23a69f),
// the folded QueryInterface / AddRef / Release. At the end the state goes by its last Release or by its deleting destructor
// with flags 0 (0x239cf7, 0x239cdd), before or after the test lets go of the music (0x238e60, 0x238e00).
//
// The fakes are tests/audio_music_world.h's. cTSString::Construct is stood in (its text is the case's); the sound's properties are a real cTSAudioEvent, logged by content. After every call: the
// result, every field of the state and the music, the event log, the fakes' counts.
//
// 0x23a166 and 0x23a0db narrowed: the reference handed in is empty, as every caller clears it first; the original stores over
// what it held without a release (0x23a1c8, 0x23a13d).
// 0x238d24 narrowed: it leaves the position and the direction (+0x18..+0x30) as the memory was (no store there between
// 0x238d24 and 0x238dfd); ours are zero (DEVIATION(init) in the source), so the original's are zeroed after it ran.
#include "audio_music_world.h"
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "audio/cTSAudioMusicManagerState.h"
#include "audio/cTSAudioMusicPlayingInstance.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace musicinstance_test {

using namespace musicworld;
using Instance = cTSAudioMusicPlayingInstance;
using State = cTSAudioMusicManagerState;
using Vec3 = Instance::Vec3;

const vtpair::Entry kPairs[] = {
    {"cTSAudioMusicPlayingInstance", 0xdac9dc, [] { return musicfx::OurTable<Instance, 0>(uint64_t(0), 0u); }},
    {"cTSAudioMusicPlayingInstance+8", 0xdac9f8, [] { return musicfx::OurTable<Instance, 8>(uint64_t(0), 0u); }},
};
REGISTER_VT_PAIRS(kPairs);

constexpr uint32_t kStateTag = 0x7d000000, kMusicTag = 0x7e000000, kPageTag = 0x7c000000;
constexpr unsigned kMusic = 4;

Instance *gMusic[kMusic]; // each with the test's reference
unsigned gMade;

Instance *MakeMusic(unsigned index, uint32_t r)
{
    void *const memory = ::operator new(sizeof(Instance));
    std::memset(memory, 0xc5, sizeof(Instance));
    const uint64_t sound = uint64_t(r) << 32 | (r * 31u);
    const uint32_t object = r % 4;
    if (gOurs) {
        ::new (memory) Instance(sound, object);
    } else {
        gCtx->Original<void *(__thiscall *)(void *, uint64_t, uint32_t)>(0x238d24)(memory, sound, object);
        std::memset(static_cast<uint8_t *>(memory) + 0x18, 0, 0x18); // see the file comment
    }
    svcfx::AddRange(memory, sizeof(Instance), kMusicTag + index * 0x1000);
    auto *const music = static_cast<Instance *>(memory);
    Slot<uint32_t>(music, 1);
    return music;
}

void Dump(Blob &b, Instance *music)
{
    b.push_back(vtpair::ToGame(vtpair::WordAt(music)));
    b.push_back(music->mRefCount);
    b.push_back(vtpair::ToGame(vtpair::WordAt(music, 8)));
    for (uint32_t offset = 0x0c; offset < sizeof(Instance); offset += 4) {
        if (offset == 0x14) b.push_back(svcfx::Norm(shape::Word(music, offset)));
        else if (offset < 0x58 || offset >= 0x78) b.push_back(shape::Word(music, offset));
    }
    Text(b, &music->mName);
}

uint32_t IndexOf(const Instance *music)
{
    if (!music) return 0;
    for (unsigned i = 0; i < gMade; ++i)
        if (gMusic[i] == music) return i + 1;
    return 0xbad;
}

void Dump(Blob &b, State *state)
{
    b.push_back(vtpair::ToGame(vtpair::WordAt(state)));
    b.push_back(state->mRefCount);
    b.push_back(state->mId);
    b.push_back(uint32_t(state->mInstances.size()));
    for (const auto &music : state->mInstances) b.push_back(IndexOf(music.Get()));
    b.push_back(vtpair::ToGame(vtpair::WordAt(state, 0x14)));
    b.push_back(state->mLock.mBlock->lockCount);
}

// What is already set when the sound manager is asked.
State *gState;
void WatchMusic()
{
    Ev(uint32_t(gState->mInstances.size()));
    for (unsigned i = 0; i < gMade; ++i) {
        Ev(gMusic[i]->mPlaying);
        Ev(gMusic[i]->mPaused);
        Ev(gMusic[i]->mElapsed);
    }
}

struct Op {
    unsigned kind;
    uint32_t arg, arg2;
};
constexpr unsigned kKinds = 44;

Vec3 Place(uint32_t r)
{
    const auto one = [](uint32_t v) { return v % 7 == 0 ? 0.0f : v % 41 == 0 ? 1e25f : v % 11 == 0 ? 7e6f : float(int32_t(v % 2001) - 1000) / 7.0f; };
    return r % 9 == 0 ? Vec3{1.0f, 2.0f, 3.0f} : Vec3{one(r), one(r >> 9), one(r >> 18)};
}
float Seconds(uint32_t r) { return r % 3 ? float(r % 100) / 8.0f : 0.0f; }

void OnMusic(Blob &b, Instance *music, const Op &op)
{
    const uint32_t a = op.arg2;
    switch (op.kind) {
    case 0: b.push_back(Call<0x238ec4>(music, &Instance::Init)); break;
    case 1: b.push_back(Call<0x239b65>(music, &Instance::Shutdown)); break;
    case 2:
    case 3:
    case 4: b.push_back(Call<0x238fa9>(music, &Instance::Play)); break;
    case 5: Call<0x239bae>(music, &Instance::Stop, a % 2 != 0); break;
    case 6: Call<0x239555>(music, &Instance::Restart); break;
    case 7: Call<0x238f17>(music, &Instance::Pause, Seconds(a)); break;
    case 8: Call<0x2395d0>(music, &Instance::Resume, Seconds(a)); break;
    case 9:
    case 10: Call<0x239c38>(music, &Instance::Update, a % 4000); break;
    case 11: b.push_back(gOurs ? music->IsPlaying() : gCtx->Original<bool(__thiscall *)(const void *)>(0x238eef)(music)); break;
    case 12:
    case 13:
    case 14: {
        auto *const list = a % 6 ? reinterpret_cast<cITSAudioSoundPlaylist *>(&F(a % 2 ? kPlaylistA : kPlaylistB)) : nullptr;
        Call<0x239787>(music, &Instance::SetPlaylist, list);
        break;
    }
    case 15: {
        cRZString name;
        name.mString = kNames[a % std::size(kNames)];
        Call<0x23978f>(music, &Instance::SetName, name);
        break;
    }
    case 16: Call<0x23974d>(music, &Instance::SetPlaced, a % 3 != 0); break;
    case 17: Call<0x239850>(music, &Instance::SetCategory, a % 5); break;
    case 18: Call<0x239840>(music, &Instance::SetRoom, a % 3); break;
    case 19: Call<0x239740>(music, &Instance::SetLevel, int32_t(a % 3) - 1); break;
    case 20: Call<0x2397a2>(music, &Instance::SetPosition, Place(a)); break;
    case 21: Call<0x239677>(music, &Instance::SetDirection, Place(a)); break;
    case 22: Call<0x23985a>(music, &Instance::SetVolume, Seconds(a)); break;
    case 23: Call<0x239757>(music, &Instance::SetLowPass, a); break;
    case 24: Call<0x239707>(music, &Instance::SetHighPass, a); break;
    case 25:
    case 26: // told of a finished sound: this one's or another
        gEventSound = a % 3 ? music->mInstanceId : a % 7;
        b.push_back(Slot<bool>(reinterpret_cast<uint8_t *>(music) + 8, 3, &F(kEvent)));
        break;
    default: {
        const uint32_t iids[] = {1, Instance::kHandlerIid, 0x12345678};
        void *const face = reinterpret_cast<uint8_t *>(music) + (a % 2 ? 8 : 0);
        void *out = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
        const bool ok = Slot<bool>(face, 0, iids[a / 2 % 3], &out);
        b.push_back(ok);
        b.push_back(svcfx::NormOut(P(out)));
        if (!ok) break;
        b.push_back(Slot<uint32_t>(face, 1));
        b.push_back(Slot<uint32_t>(out, 2));
        b.push_back(Slot<uint32_t>(face, 2));
        break;
    }
    }
}

void Found(Blob &b, bool ok, Instance *music)
{
    b.push_back(ok);
    b.push_back(IndexOf(music));
}

void OnState(Blob &b, State *state, Instance *music, const Op &op)
{
    const uint32_t a = op.arg2;
    switch (op.kind) {
    case 28:
    case 29:
    case 30: Call<0x239d16>(state, &State::Add, a, music); break;
    case 31: Call<0x23a394>(state, &State::RemoveByObjectId, a % 5); break;
    case 32: {
        cRZAutoRefCount<Instance> out;
        const bool ok = Call<0x23a166>(state, &State::FindByObjectId, a % 5, &out);
        Found(b, ok, out.Get());
        break;
    }
    case 33: {
        cRZAutoRefCount<Instance> out;
        const bool ok = Call<0x23a0db>(state, &State::FindByInstanceId, a % 4 ? music->mInstanceId : a % 5, &out);
        Found(b, ok, out.Get());
        break;
    }
    case 34:
    case 35: {
        Instance *out = music;
        Instance **const to = a % 11 ? &out : nullptr;
        const Vec3 place = Place(op.arg / 4);
        bool ok;
        if (a / 11 % 3 == 0) ok = Call<0x239d8d>(state, &State::FindClosestInRoom, place, a / 33 % 3, to);
        else if (a / 11 % 3 == 1) ok = Call<0x239eab>(state, &State::FindClosestOnLevel, place, int32_t(a / 33 % 3) - 1, to);
        else ok = Call<0x239fc9>(state, &State::FindClosest, place, to);
        Found(b, ok, out);
        break;
    }
    case 36: b.push_back(Call<0x23a1f1>(state, &State::IsAnyPlaying)); break;
    case 37: Call<0x23a25e>(state, &State::PauseAll, Seconds(a)); break;
    case 38: Call<0x23a457>(state, &State::ResumeAll, Seconds(a)); break;
    case 39: Call<0x23a6a7>(state, &State::UpdateAll, a % 4000); break;
    case 40: Call<0x23a609>(state, &State::SetVolume, Seconds(a)); break;
    case 41: a % 2 ? Call<0x23a57b>(state, &State::SetLowPass, a) : Call<0x23a4ed>(state, &State::SetHighPass, a); break;
    case 42:
        if (a % 3 == 0) Call<0x23a2f4>(state, &State::StopAll);
        else if (a % 3 == 1) b.push_back(Call<0x23a69f>(state, &State::Shutdown));
        break;
    default: {
        void *out = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
        const bool ok = Slot<bool>(state, 0, a % 2, &out);
        b.push_back(ok);
        b.push_back(svcfx::NormOut(P(out)));
        if (ok) b.push_back(Slot<uint32_t>(state, 1)), b.push_back(Slot<uint32_t>(state, 2)), b.push_back(Slot<uint32_t>(state, 2));
        break;
    }
    }
}

} // namespace musicinstance_test

using namespace musicinstance_test;

DIFF_TEST(AudioMusicInstance_Run, 0x238d24)
{
    const Scope scope(ctx);
    for (uint32_t seed = 1; seed <= 3000; ++seed) {
        std::mt19937 rng(seed);
        std::vector<Op> ops;
        for (unsigned n = 5 + rng() % 60; n-- > 0;) ops.push_back({rng() % kKinds, rng(), rng()});
        const unsigned music = 1 + rng() % kMusic;
        const uint32_t end = rng(), first = rng();
        std::vector<Blob> results[2];
        for (int side = 0; side < 2; ++side) {
            gOurs = side == 1;
            BuildFakes(seed);
            musicfx::BuildPool();
            svcfx::AddRange(musicfx::gPages, musicfx::kPageSize * musicfx::kPages, kPageTag);
            gNextSound = 0;
            void *const memory = ::operator new(sizeof(State));
            std::memset(memory, 0xc5, sizeof(State));
            if (gOurs) ::new (memory) State(seed * 3);
            else ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x239c97)(memory, seed * 3);
            auto *const state = static_cast<State *>(memory);
            svcfx::AddRange(state, sizeof(State), kStateTag);
            gState = state;
            gWatch = &WatchMusic;
            Slot<uint32_t>(state, 1);
            for (gMade = 0; gMade < music; ++gMade) {
                gMusic[gMade] = MakeMusic(gMade, first * (gMade + 1));
                gMusic[gMade]->SetPlaylist(reinterpret_cast<cITSAudioSoundPlaylist *>(&F(kPlaylistA)));
            }
            const auto record = [&](Blob b) {
                b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
                svcfx::gEv.clear();
                svcfx::CaptureFakes(b);
                b.push_back(*GameAddress<uint32_t>(0x10f51a8) != 0);
                results[side].push_back(std::move(b));
            };
            {
                Blob b;
                Dump(b, state);
                for (unsigned i = 0; i < gMade; ++i) Dump(b, gMusic[i]);
                record(std::move(b));
            }
            for (size_t i = 0; i < ops.size(); ++i) {
                gRng.seed(seed * 1000 + uint32_t(i));
                if (gRng() % 8 == 0) SetWorld(gRng());
                Blob b;
                Instance *const one = gMusic[ops[i].arg % gMade];
                if (ops[i].kind < 28) OnMusic(b, one, ops[i]);
                else OnState(b, state, one, ops[i]);
                Dump(b, state);
                for (unsigned k = 0; k < gMade; ++k) Dump(b, gMusic[k]);
                record(std::move(b));
            }
            // The end: the state first or the music first.
            gWatch = nullptr;
            for (int step = 0; step < 2; ++step) {
                Blob b;
                if ((step == 0) == (end % 2 == 0)) {
                    if (end / 2 % 3) {
                        b.push_back(Slot<uint32_t>(state, 2));
                    } else {
                        b.push_back(svcfx::Norm(Slot<uint32_t>(state, 3, 0u)));
                        ::operator delete(memory);
                    }
                } else {
                    for (unsigned k = 0; k < gMade; ++k) b.push_back(Slot<uint32_t>(gMusic[k], 2));
                }
                record(std::move(b));
            }
            svcfx::gRanges.clear();
        }
        for (size_t i = 0; i < results[0].size(); ++i)
            if (!svcfx::Same(ctx, results[0][i], results[1][i], "AudioMusicInstance_Run", seed)) {
                ctx.Fail("  at op %u of %u (kind %u)", unsigned(i), unsigned(ops.size()), i && i <= ops.size() ? ops[i - 1].kind : 99u);
                return;
            }
    }
}
