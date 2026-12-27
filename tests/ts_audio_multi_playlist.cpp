// Differential test for cTSAudioSoundMultiPlaylist (src/audio/cTSAudioSoundMultiPlaylist.h, lane 261225zq). The image's object is
// made by the image's own creator (0x2345c2) and called through the game's vtables; ours through ours. The playlists in it are
// fakes that log and play a few sounds, then say 0 until they are reset. Compared: every result, the calls of the playlists in
// order, their references, the object's fields (the current playlist by its position) and vtables, what is left on the heap.
//
// Narrowings:
// - 0x234473 starts the current playlist (+0x28) as null (0x2344c0), ours at the end (DEVIATION(init) in the source): it is compared from the
//   first Init on, which sets it either way.
// - 0x23455d (Add) and 0x234605 (PickSoundId) run with a current playlist when they would use one. The original reads the end of
//   the list as a playlist when the first came after Init or a Reset, and a freed node after Clear (0x23471c) or the removal of
//   the current one (0x2346e8), until the next Reset. AudioSoundMultiPlaylist_CurrentGone has what ours does then
//   (DEVIATION(ub-fix)).
// - 0x234605 runs with a playlist that has a sound whenever one says it has: it asks them round and round for ever otherwise
//   (0x234646), on both sides, and a playlist with sounds gives one after its Reset.
#include "fuzz_helpers.h"
#include "hit_audio_resources.h"

#include "audio/cTSAudioSoundMultiPlaylist.h"

#include <algorithm>
#include <array>
#include <iterator>

namespace {

using namespace hitfx;
using Multi = cTSAudioSoundMultiPlaylist;

const vtpair::Entry kPairs[] = {
    {"cTSAudioSoundMultiPlaylist", 0xdabd3c, [] { return OurTable<Multi, 0>(); }},
    {"cTSAudioSoundMultiPlaylist+8", 0xdabd58, [] { return OurTable<Multi, 8>(); }},
};
REGISTER_VT_PAIRS(kPairs);

template <class T> T *At(uint32_t word) { return reinterpret_cast<T *>(uintptr_t(word)); }

class FakePlaylist : public cITSAudioSoundPlaylist {
public:
    uint32_t number = 0, count = 0, at = 0;
    int refs = 0;
    bool answer = false;

    uint32_t Say(uint32_t slot, uint32_t value = 0)
    {
        Ev(0x700 + slot);
        Ev(number);
        Ev(value);
        return answer;
    }
    bool QueryInterface(uint32_t, void **) override { Unexpected("QueryInterface"); }
    uint32_t AddRef() override { return uint32_t(++refs); }
    uint32_t Release() override { return uint32_t(--refs); }
    bool Init() override { Unexpected("Init"); }
    bool Shutdown() override { Unexpected("Shutdown"); }
    void SetFlags(uint32_t flags) override { Say(5, flags); }
    void ClearFlags(uint32_t flags) override { Say(6, flags); }
    bool Add(uint64_t id) override { return Ev(uint32_t(id >> 32)), Say(7, uint32_t(id)); }
    bool Remove(uint64_t id) override { return Ev(uint32_t(id >> 32)), Say(8, uint32_t(id)); }
    bool Clear() override { Unexpected("Clear"); }
    uint32_t GetCount() override { return Say(10), count; }
    void Shuffle() override { Say(11); }
    uint64_t PickSoundId() override
    {
        Say(12, at);
        if (at == count) return 0;
        ++at;
        return uint64_t(number * 3 + at) << 32 | (at % 2 ? 0 : 7); // the low half alone does not tell
    }
    const SoundIdList *GetSoundIds() override { Unexpected("GetSoundIds"); }
    void Reset() override { Say(14), at = 0; }
};
FakePlaylist gLists[5];

uint32_t gPicked, gWrapped;

// The current playlist's position; the number of playlists when at the end.
uint32_t CurrentAt(Multi *multi)
{
    return uint32_t(std::distance(multi->mPlaylists.begin(), multi->mCurrent));
}

} // namespace

// 0x2345c2 0x234473 0x2344ce 0x2344ee 0x23450d 0x23455d 0x234577 0x2345a0 0x234605 0x234656 0x234696 0x2346ba 0x2346e8 0x23471c
// 0x234727 0x23474d and the folded 0x2342a0 0x23443a 0x6c6b0.
DIFF_TEST(AudioSoundMultiPlaylist_Run, 0x2345c2)
{
    CheckSlots(ctx, 0xdabd3c, {{0, 0x234656}, {3, 0x2344ee}});
    CheckSlots(ctx, 0xdabd58, {{3, 0x2342a0}, {4, 0x23443a}, {5, 0x23474d}, {6, 0x234577}, {7, 0x23455d}, {8, 0x2346ba}, {9, 0x23471c},
                               {10, 0x2345a0}, {11, 0x234696}, {12, 0x234605}, {13, 0x6c6b0}, {14, 0x234727}, {15, 0x23450d}, {16, 0x2346e8}});
    Heap heap(ctx);
    gPicked = gWrapped = 0;
    for (const uint32_t seed : fuzz::Seeds(5000)) {
        if (!ctx.failures.empty()) break;
        Compare(ctx, "multi playlist", seed, [&](int side) {
            std::mt19937 rng(seed);
            for (uint32_t i = 0; i < std::size(gLists); ++i) {
                gLists[i].number = i, gLists[i].count = rng() % 4, gLists[i].at = gLists[i].refs = 0;
                gLists[i].answer = rng() % 3 == 0;
            }
            void *const face = side ? static_cast<void *>(Multi::Create()) : ctx.Original<void *(__cdecl *)()>(0x2345c2)();
            void *const object = static_cast<uint8_t *>(face) - 8;
            auto *const multi = static_cast<Multi *>(object);
            Ev(CallSlot<uint32_t>(face, 1));
            bool current = false; // +0x28 is a place in the list
            for (uint32_t step = 3 + rng() % 25; step > 0; --step) {
                const unsigned operation = rng() % 18;
                Ev(operation);
                const bool plays = !shape::Word(object, 0x10) || (current && CurrentAt(multi) != multi->mPlaylists.size());
                switch (operation) {
                case 0: {
                    void *out = At<void>(kUntouched);
                    void *const from = rng() % 2 ? face : object;
                    const uint32_t iids[] = {1, cITSAudioSoundPlaylist::kIid, cITSAudioSoundMultiPlaylist::kIid, 0x99};
                    const bool answered = CallSlot<bool>(from, 0, iids[rng() % 4], &out);
                    Ev(answered);
                    Ev(P(out) == kUntouched ? kUntouched : P(out) - P(object));
                    if (answered) Ev(CallSlot<uint32_t>(from, 2));
                    break;
                }
                case 1:
                case 2:
                    current |= !shape::Word(object, 0x10);
                    Ev(CallSlot<bool>(face, 3));
                    break;
                case 3: Ev(CallSlot<bool>(face, 4)); break;
                case 4: CallSlot<void>(face, 5, uint32_t(rng() % 8)); break;
                case 5: CallSlot<void>(face, 6, uint32_t(rng() % 8)); break;
                case 6:
                    if (plays) Ev(CallSlot<bool>(face, 7, uint64_t(rng()) << 32 | rng()));
                    break;
                case 7: Ev(CallSlot<bool>(face, 8, uint64_t(rng()) << 32 | rng())); break;
                case 8:
                    if (rng() % 3) break;
                    Ev(CallSlot<bool>(face, 9));
                    current = false;
                    break;
                case 9: Ev(CallSlot<uint32_t>(face, 10)); break;
                case 10:
                    CallSlot<void>(face, 11);
                    current = true;
                    break;
                case 11: CallPlainSlots(face, {{13, 0, 'w'}}, rng); break;
                case 12:
                    CallSlot<void>(face, 14);
                    current = true;
                    break;
                case 13:
                case 14:
                    CallSlot<void>(face, 15, static_cast<cITSAudioSoundPlaylist *>(rng() % 8 ? &gLists[rng() % std::size(gLists)] : nullptr));
                    break;
                case 15: {
                    cITSAudioSoundPlaylist *const list = &gLists[rng() % std::size(gLists)];
                    if (current && CurrentAt(multi) != multi->mPlaylists.size()) {
                        const auto found = std::find_if(multi->mPlaylists.begin(), multi->mPlaylists.end(),
                                                        [&](const auto &held) { return held.Get() == list; });
                        current = found != multi->mCurrent;
                    }
                    Ev(CallSlot<bool>(face, 16, list));
                    break;
                }
                default: {
                    uint32_t sounds = 0;
                    for (const auto &list : multi->mPlaylists) sounds += static_cast<FakePlaylist *>(list.Get())->count;
                    if (!plays && sounds) break;
                    for (uint32_t picks = 1 + rng() % 8; picks > 0; --picks) {
                        const uint32_t before = current ? CurrentAt(multi) : 0;
                        const uint64_t id = CallSlot<uint64_t>(face, 12);
                        Ev(uint32_t(id));
                        Ev(uint32_t(id >> 32));
                        gPicked += id != 0;
                        gWrapped += id && CurrentAt(multi) < before;
                    }
                }
                }
                LogVTable(object, 0, side, 0xdabd3c);
                LogVTable(object, 8, side, 0xdabd58);
                for (const uint32_t at : {4, 0xc, 0x18, 0x1c}) Ev(shape::Word(object, at));
                Ev(multi->mInitialized);
                for (const auto &list : multi->mPlaylists) Ev(static_cast<FakePlaylist *>(list.Get())->number);
                if (current) Ev(CurrentAt(multi));
                for (const FakePlaylist &list : gLists) Ev(uint32_t(list.refs));
            }
            if (rng() % 2) {
                Ev(CallSlot<uint32_t>(rng() % 2 ? face : object, 2));
            } else {
                Ev(CallSlot<void *>(object, 3, 0u) == object);
                ::operator delete(object);
            }
            for (const FakePlaylist &list : gLists) Ev(uint32_t(list.refs));
        });
    }
    fuzz::RequireOccurred(ctx, "a sound picked", gPicked, 1000);
    fuzz::RequireOccurred(ctx, "the first playlist again after the last", gWrapped, 100);
}

// Ours only: the first playlist plays when none did, then the one after a removed one.
DIFF_TEST(AudioSoundMultiPlaylist_CurrentGone, 0x23455d, 0x234605, 0x2346e8, 0x23471c)
{
    for (uint32_t i = 0; i < std::size(gLists); ++i) gLists[i].number = i, gLists[i].count = 2, gLists[i].at = 0, gLists[i].answer = true;
    const auto check = [&](bool right, const char *what) {
        ++ctx.cases;
        if (!right) ctx.Fail("%s", what);
    };
    const auto picksFrom = [](Multi &multi, uint32_t number) { return multi.PickSoundId() >> 32 == number * 3 + gLists[number].at; };
    Multi multi;
    multi.Init();
    check(!multi.Add(5) && !multi.PickSoundId(), "a list without playlists plays");
    for (uint32_t i = 0; i < 3; ++i) multi.AddPlaylist(&gLists[i]);
    check(multi.Add(5), "no playlist took the sound");
    check(picksFrom(multi, 0), "the first playlist does not play");
    check(multi.RemovePlaylist(&gLists[0]) && picksFrom(multi, 1), "the one after the removed one does not play");
    check(multi.RemovePlaylist(&gLists[2]) && multi.RemovePlaylist(&gLists[1]) && !multi.PickSoundId(), "a removed one plays");
    multi.AddPlaylist(&gLists[3]);
    check(picksFrom(multi, 3), "the only playlist does not play");
    check(multi.Clear() && multi.mCurrent == multi.mPlaylists.end() && !multi.Add(5), "a forgotten one plays");
    multi.AddPlaylist(&gLists[4]);
    check(picksFrom(multi, 4), "the first one after Clear does not play");
}
