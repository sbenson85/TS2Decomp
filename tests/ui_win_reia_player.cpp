// Differential tests for cTSWinReiaPlayer (0x168 bytes, vtables 0xdf6074, +0xf8 0xdf632c), the window that plays the UI's
// Reia movies. docs/subsystems/ui-game/game-state-and-save.md, "The loading screen and the Reia player".
//
// Each scenario runs on an object the original built and on ours, each called through its own vtables; the logs hold every
// call with an effect and, after each step, all the player holds, the pixels of its frame buffer included. The movies are
// made up here from the format's rules.
//
// Narrowings:
//   - 0x740d7e leaves all but the frame buffer (0x740db4), the stopwatch and the movie's data (0x740dd0 to 0x740ddc)
//     unset, ours clears the rest: both sides are built on zeros here.
//   - 0x7413af divides by the movie's rate (0x7414a9): a rate of 0, which no movie has, is not tried.
#include "ui_winproc_neighborhood_fx.h"

#include "fuzz_helpers.h"
#include "ui/cTSWinReiaPlayer.h"
#include "vt_pairs.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <functional>
#include <random>
#include <string>
#include <vector>

namespace vacdlg {
inline const ClassFacts kReiaPlayer{
    0x168,
    0x740d7e,
    0x740ded,
    {{0, cTSWinReiaPlayer::kOriginalVTable, 173}, {0xf8, cTSWinReiaPlayer::kOriginalPlayerVTable, 12}}};
template <> inline const ClassFacts &FactsOf<cTSWinReiaPlayer>() { return kReiaPlayer; }
} // namespace vacdlg

using namespace hoodfx;

namespace {

using Player = cTSWinReiaPlayer;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinReiaPlayer+0", Player::kOriginalVTable, &Player::OwnVTable},
    {"cTSWinReiaPlayer+f8", Player::kOriginalPlayerVTable, &Player::OwnPlayerVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kFace = 0xf8;
constexpr uint32_t kSlotActivate = 4, kSlotTeardown = 5, kSlotDraw = 101, kSlotTick = 164, kSlotDelete = 170;
constexpr uint32_t kSlotGetWindow = 3, kSlotPlay = 4, kSlotPlayData = 5, kSlotFrameSize = 6, kSlotFrameCount = 7,
                   kSlotFrame = 8, kSlotPlayUntil = 9, kSlotGetPlayUntil = 10, kSlotIsPlaying = 11;
constexpr uint32_t kMovieType = 0x856ddbac;

// ---- movies ----------------------------------------------------------------------------------------------------------

struct Movie {
    std::vector<uint8_t> bytes;

    void Add(uint32_t word)
    {
        const auto *const p = reinterpret_cast<const uint8_t *>(&word);
        bytes.insert(bytes.end(), p, p + 4);
    }
    void SetWord(size_t index, uint32_t word) { std::memcpy(bytes.data() + 4 * index, &word, 4); }

    Movie(uint32_t width, uint32_t height, uint32_t rate, uint32_t scale, uint32_t frames, uint32_t moreHead)
    {
        for (uint32_t word : {0x46464952u, 0x1234u, 0x61696552u, 0x64616568u, 0x18 + moreHead, 1u, width, height, rate, scale,
                              frames})
            Add(word);
        bytes.resize(bytes.size() + moreHead, 0xee);
    }
    void AddFrame(const std::vector<uint8_t> &data, uint32_t tag = 0x656d7266)
    {
        Add(tag);
        Add(static_cast<uint32_t>(data.size()));
        bytes.insert(bytes.end(), data.begin(), data.end());
        if (data.size() % 2) bytes.push_back(0xdd);
    }
};

// The runs of a tile's 1024 pixels. The last one may be longer than what is left of the tile.
void AddTile(std::vector<uint8_t> &data, std::mt19937 &rng)
{
    const auto pixel = [&] {
        for (int i = 0; i < 3; ++i) data.push_back(static_cast<uint8_t>(rng() >> 9));
    };
    for (int32_t left = 1024; left > 0;) {
        int32_t count = static_cast<int8_t>(rng() >> 11);
        if (rng() % 16 == 0) count = rng() % 2 ? -128 : 127;
        const int32_t pixels = count < 0 ? 1 - count : count + 1;
        if (pixels > left && rng() % 8) continue;
        data.push_back(static_cast<uint8_t>(count));
        for (int32_t i = 0; i < (count < 0 ? 1 : pixels); ++i) pixel();
        left -= pixels;
    }
}

Movie MakeMovie(std::mt19937 &rng)
{
    constexpr uint32_t kSizes[] = {1, 31, 32, 33, 64, 65, 90};
    const uint32_t width = kSizes[rng() % std::size(kSizes)], height = kSizes[rng() % std::size(kSizes)];
    const uint32_t frames = rng() % 7;
    Movie movie(width, height, 1 + rng() % 30, 1 + rng() % 3, frames, rng() % 3 ? 0 : 2 * (rng() % 5));
    const uint32_t tiles = ((width + 31) / 32) * ((height + 31) / 32);
    for (uint32_t frame = 0; frame < frames + 2; ++frame) {
        std::vector<uint8_t> data;
        const uint32_t changed = rng() % 4;
        for (uint32_t tile = 0; tile < tiles; ++tile) {
            const bool isChanged = changed != 0 && rng() % 4 < changed;
            data.push_back(isChanged ? static_cast<uint8_t>(1 + rng() % 255) : 0);
            if (isChanged) AddTile(data, rng);
        }
        if (rng() % 3 == 0) data.push_back(0x77); // bytes no tile needs
        movie.AddFrame(data, frame == frames || rng() % 24 == 0 ? 0x74696157 : 0x656d7266);
    }
    movie.bytes.resize(movie.bytes.size() + 16, 0xcc);
    return movie;
}

// ---- the world -------------------------------------------------------------------------------------------------------

// A frame buffer with room for its pixels.
struct Pixels : Obj {
    uint32_t width = 0, height = 0, stride = 0;
    std::vector<uint32_t> pixels;
    bool locks = true;

    explicit Pixels(const std::string &label) : Obj(label)
    {
        faces[kIidBuffer] = this;
        On<3, 4>([this](const uint32_t *a) {
            Log(name + ".Init(" + N(a[0]) + "," + N(a[1]) + "," + N(a[2]) + "," + X(a[3]) + ")");
            difftest::NotCounted quiet;
            width = a[0], height = a[1], stride = width + 5;
            pixels.assign(size_t{stride} * height, 0x33333333);
            return Bool(true);
        });
        On<6, 1>([this](const uint32_t *a) { return Log(name + ".Lock(" + X(a[0]) + ") " + N(locks)), Bool(locks); });
        On<7, 1>([this](const uint32_t *a) { return Log(name + ".Unlock(" + X(a[0]) + ")"), Bool(true); });
        On<18, 2>([this](const uint32_t *a) {
            Log(name + ".Fill(" + X(a[0]) + "," + (a[1] ? "part" : "all") + ")");
            for (uint32_t y = 0; y < height; ++y) std::fill_n(pixels.data() + size_t{y} * stride, width, a[0]);
            return Bool(true);
        });
        On<34, 0>([this](const uint32_t *) { return U(pixels.data()); });
        On<35, 0>([this](const uint32_t *) { return stride * 4; });
    }
    uint32_t Hash() const
    {
        uint32_t hash = 2166136261u;
        for (uint32_t pixel : pixels) hash = (hash ^ pixel) * 16777619u;
        return hash;
    }
};

struct PlayerWorld : HoodWorld {
    Obj context{"context"}, record{"record"}, recordSource{"recordSource"};
    Pixels *buffer = nullptr;
    int bufferCount = 0;
    bool bufferLocks = true;
    std::vector<uint8_t> file; // what the record holds
    bool haveResources = true, haveRecord = true, recordReads = true;

    explicit PlayerWorld(difftest::Context &ctx) : HoodWorld(ctx)
    {
        difftest::NotCounted quiet;
        cells.Set(0x10f51ac, &winMgr);
        cells.Set(0x10cb654, 0x3f800000u); // the stopwatch's scale for microseconds
        const auto note = [](const char *what) {
            return [what](const uint32_t *) { return Log("winMgr." + std::string(what)), Bool(true); };
        };
        winMgr.On<18, 1>(note("RegisterWindow"));
        winMgr.On<19, 1>(note("UnregisterWindow"));
        winMgr.On<20, 1>(note("OnWindowRemoved"));
        winMgr.On<25, 0>([](const uint32_t *) { return 0u; });
        winMgr.On<27, 1>(note("AddTimerWindow"));
        winMgr.On<28, 1>(note("RemoveTimerWindow"));
        winMgr.On<37, 0>([](const uint32_t *) { return 0u; });
        winMgr.On<39, 0>([](const uint32_t *) { return 0u; });
        com.On<3, 3>([this](const uint32_t *a) {
            Log("make " + X(a[0]));
            difftest::NotCounted quietly;
            buffer = &Make<Pixels>("buffer" + N(++bufferCount));
            buffer->locks = bufferLocks;
            return Bool(buffer->Query(a[1], a[2]));
        });
        context.On<19, 0>([](const uint32_t *) { return Log("context.ResetState"), 0u; });
        context.On<21, 1>([](const uint32_t *a) { return Log("context.SetColor(" + X(a[0]) + ")"), 0u; });
        context.On<29, 0>([](const uint32_t *) { return Log("context.ClearTexture"), 0u; });
        context.On<30, 5>([](const uint32_t *a) {
            return Log("context.SetTexture(" + NameOf(a[0]) + "," + X(a[1]) + "," + X(a[2]) + "," + X(a[3]) + "," + X(a[4]) +
                       ")"),
                   0u;
        });
        context.On<36, 1>([](const uint32_t *a) {
            const auto *r = reinterpret_cast<const int32_t *>(a[0]);
            return Log("context.FillRect(" + N(r[0]) + "," + N(r[1]) + "," + N(r[2]) + "," + N(r[3]) + ")"), 0u;
        });
        framework.On<5, 3>([this, others = framework.on[5]](const uint32_t *a) {
            if (a[0] != 0x056b906e || a[1] != 0x656b8efc) return others(a);
            if (haveResources) ++recordSource.refs;
            Put(a[2], haveResources ? &recordSource : nullptr);
            return Bool(haveResources);
        });
        recordSource.On<39, 3>([this](const uint32_t *a) {
            const auto *key = reinterpret_cast<const uint32_t *>(a[0]);
            Log("OpenRecord(" + X(key[0]) + "," + X(key[1]) + "," + X(key[2]) + "," + X(key[3]) + "," + N(a[2]) + ")");
            Put(a[1], haveRecord ? &record : nullptr);
            if (haveRecord) ++record.refs;
            return Bool(haveRecord);
        });
        record.On<6, 0>([](const uint32_t *) { return Log("record.Close"), Bool(true); });
        record.On<8, 2>([this](const uint32_t *a) {
            Log("record.ReadBytes(" + N(static_cast<int32_t>(a[1])) + ")");
            if (recordReads) std::memcpy(reinterpret_cast<void *>(a[0]), file.data(), a[1]);
            return Bool(recordReads);
        });
        record.On<10, 0>([this](const uint32_t *) { return static_cast<uint32_t>(file.size()); });
        for (Obj *object : {&context, &record, &recordSource, &winMgr}) watched.push_back(object);
        gLog.clear();
    }
};

void LogPlayer(Player &player, const PlayerWorld &world, const uint8_t *movie)
{
    const uint8_t *const data = player.mMovie.empty() ? movie : reinterpret_cast<const uint8_t *>(player.mMovie.data());
    std::string line = "at " + (player.mPosition ? N(static_cast<int32_t>(player.mPosition - data)) : "none");
    line += ", frame " + N(static_cast<int32_t>(player.mFrame)) + " until " + N(static_cast<int32_t>(player.mPlayUntil)) +
            ", time " + N(static_cast<int32_t>(player.mTimeSinceFrame)) + " of " + N(static_cast<int32_t>(player.mFrameTime)) +
            ", watch " + N(player.mWatch.mMode) + ":" + N(static_cast<int32_t>(player.mWatch.mStart)) + "+" +
            N(static_cast<int32_t>(player.mWatch.mAccumulated)) + ", movie of " + N(static_cast<int32_t>(player.mMovie.size())) +
            ", flags " + X(player.mFlags) + (player.mNeedsRedraw ? ", redraws" : "") + ", refs " +
            N(static_cast<int32_t>(player.mRefCount)) + ", header";
    uint32_t header[sizeof(ReiaMovieHeader) / 4];
    std::memcpy(header, &player.mHeader, sizeof header);
    for (uint32_t word : header) line += " " + X(word);
    Log(line);
    if (player.mFrameBuffer) Log(NameOf(U(player.mFrameBuffer.Get())) + " pixels " + X(world.buffer->Hash()));
}

template <class Build, class Scenario>
void ComparePlayers(difftest::Context &ctx, const std::string &what, const std::string &expected, Build build,
                    Scenario scenario)
{
    CompareSides<Player, PlayerWorld>(ctx, what, expected, build, scenario);
}
void AsItIs(PlayerWorld &) {}
bool Holds(const std::string &part)
{
    return std::any_of(gLog.begin(), gLog.end(), [&](const std::string &l) { return l.find(part) != std::string::npos; });
}

} // namespace

DIFF_TEST(TSWinReiaPlayer_Lifetime, 0x74107c) // and 0x740d7e, 0x740ded, 0x740e5a, 0x741357, 0x7412d2, 0x741597
{
    HoodStands stands;
    std::vector<std::string> original;
    for (Route route : {Route::kOriginal, Route::kOurs}) {
        PlayerWorld world(ctx);
        gLog.clear();
        const auto create =
            route == Route::kOriginal ? ctx.Original<uint8_t *(__cdecl *)()>(0x74107c) : reinterpret_cast<uint8_t *(__cdecl *)()>(&Player::Create);
        for (int way = 0; way < 4; ++way) {
            difftest::AllocationCounter counter;
            uint8_t *const face = create();
            uint8_t *const object = face - kFace;
            auto &player = *reinterpret_cast<Player *>(object);
            Log(N(static_cast<int32_t>(_msize(object))) + " bytes, watch " + N(player.mWatch.mMode) + ", buffer " +
                NameOf(U(player.mFrameBuffer.Get())) + ", movie of " + N(static_cast<int32_t>(player.mMovie.capacity())));
            for (uint8_t *from : {object, face}) {
                for (uint32_t iid : {1u, 0x22ba0121u, 0x6da279a3u, 0x6da279a4u, 0x999u}) {
                    void *out = nullptr;
                    const bool known = CallSlot<bool>(from, 0, iid, &out);
                    Log(X(iid) + (known ? " is at " + N(static_cast<int32_t>(U(out) - U(object))) : " unknown") + ", refs " +
                        N(static_cast<int32_t>(player.mRefCount)));
                }
                Log("one more " + N(static_cast<int32_t>(CallSlot<uint32_t>(from, 1))));
                Log("one less " + N(static_cast<int32_t>(CallSlot<uint32_t>(from, 2))));
            }
            Log("window at " + N(static_cast<int32_t>(CallSlot<uint32_t>(face, kSlotGetWindow) - U(object))));
            if (way & 1) {
                Log("activated " + N(CallSlot<bool>(object, kSlotActivate)) + ", flags " + X(player.mFlags));
                Log("again " + N(CallSlot<bool>(object, kSlotActivate)));
                player.mFrameBuffer = world.Make<Pixels>("own buffer").As<cIGZBuffer>();
                if (way == 1) {
                    Log("torn down " + N(CallSlot<bool>(object, kSlotTeardown)) + ", flags " + X(player.mFlags) + ", buffer " +
                        NameOf(U(player.mFrameBuffer.Get())));
                }
            } else {
                player.mFrameBuffer = world.Make<Pixels>("own buffer").As<cIGZBuffer>();
                player.mMovie.resize(1000);
            }
            gLogReleases = true;
            bool freed;
            {
                difftest::FreeRecorder frees;
                if (way < 2) {
                    player.mRefCount = 1;
                    CallSlot<uint32_t>(face, 2);
                } else {
                    const uint32_t flags = way == 2 ? 0u : 1u;
                    Log("deleted " + N(CallSlot<uint8_t *>(object, kSlotDelete, flags) == object));
                }
                frees.Stop();
                freed = frees.Freed(object);
            }
            gLogReleases = false;
            Log(freed ? "freed" : "kept");
            if (!freed) ::operator delete(object);
            const int64_t blocks = counter.Blocks();
            Expect(ctx, 0, static_cast<uint32_t>(blocks), "blocks left, way " + N(way));
        }
        world.LogReferences();
        if (route == Route::kOriginal) original = gLog;
        else SameLogs(ctx, "player lifetime", original, gLog);
    }
}

DIFF_TEST(TSWinReiaPlayer_Runs, 0x741309)
{
    const auto original = ctx.Original<uint32_t(__thiscall *)(void *)>(0x741309);
    for (uint32_t seed : fuzz::Seeds(600)) {
        std::mt19937 rng(seed);
        uint8_t data[16];
        for (uint8_t &byte : data) byte = static_cast<uint8_t>(rng() >> 5);
        if (seed < 256) data[0] = static_cast<uint8_t>(seed);
        ReiaRunReader theirs(data), ours(data);
        const uint32_t expected = original(&theirs), pixel = ours.StartRun();
        ++ctx.cases;
        if (expected != pixel || std::memcmp(&theirs, &ours, sizeof ours) != 0)
            ctx.Fail("run %d: original %x, ours %x", static_cast<int8_t>(data[0]), expected, pixel);
    }
}

// Whole movies: played by the clock, drawn, held at a frame and let go on, decoded past their end.
DIFF_TEST(TSWinReiaPlayer_Movies, 0x740e7c) // and 0x7410c5, 0x741173, 0x7412be, 0x741390, 0x7412f5, 0x7413af
{
    HoodStands stands;
    uint64_t decoded = 0, held = 0, ended = 0, drawn = 0, behind = 0;
    for (uint32_t seed : fuzz::Seeds(400)) {
        std::mt19937 movieRng(seed);
        const Movie movie = MakeMovie(movieRng);
        const uint32_t next = seed * 7 + 1;
        ComparePlayers(ctx, "movie, seed " + std::to_string(seed), "pixels", [&](PlayerWorld &world) {
            world.bufferLocks = seed % 16 != 5;
        }, [&](Subject<Player> &player, PlayerWorld &world) {
            std::mt19937 rng(next);
            player->mDrawContext = world.context.As<cIGZDrawContext>();
            const auto show = [&] { LogPlayer(*player.get(), world, movie.bytes.data()); };
            player.template CallFace<void>(kFace, kSlotPlayData, static_cast<const void *>(movie.bytes.data()), movie.bytes.size());
            show();
            for (int step = 0; step < 14; ++step) {
                player->mNeedsRedraw = false;
                switch (rng() % 8) {
                case 0: {
                    player->mTag = rng();
                    player->mFlags = rng() % 2 ? player->mFlags | cGZWin::kFlagTinted : player->mFlags & ~cGZWin::kFlagTinted;
                    for (int i = 0; i < 2; ++i) player->mArea[i] = static_cast<int32_t>(rng() % 50);
                    for (int i = 2; i < 4; ++i) player->mArea[i] = 50 + static_cast<int32_t>(rng() % 500);
                    Log("drawn " + N(player.template Call<bool>(kSlotDraw)));
                    ++drawn;
                    break;
                }
                case 1: {
                    const uint32_t until = rng() % 3 ? rng() % 8 : 0xffffffff;
                    player.template CallFace<void>(kFace, kSlotPlayUntil, until);
                    ++held;
                    break;
                }
                case 2: {
                    // Only what is still a movie may be decoded on: past the end mark there is nothing.
                    Member(ctx, player, 0x740e7c, &Player::DecodeFrame);
                    break;
                }
                case 3: {
                    uint32_t size[3] = {7, 8, 9};
                    const bool answer = player.template CallFace<bool>(kFace, kSlotFrameSize, size); // before `size` is read
                    Log("size " + N(answer) + " " + N(size[0]) + "x" + N(size[1]) + " " + N(size[2]));
                    break;
                }
                case 4:
                    if (rng() % 3 == 0) player->mWatch.Stop();
                    break;
                default: {
                    const uint32_t frameTime = player->mFrameTime;
                    const uint32_t kWaits[] = {0, 1, frameTime / 2, frameTime - 1, frameTime, 3 * frameTime + 5, 9 * frameTime};
                    const uint32_t wait = kWaits[rng() % std::size(kWaits)];
                    world.counter += wait;
                    behind += wait > 4 * frameTime;
                    Log("ticked " + N(player.template Call<bool>(kSlotTick, 0x123u)));
                }
                }
                Log("plays " + N(player.template CallFace<bool>(kFace, kSlotIsPlaying)) + ", " +
                    N(static_cast<int32_t>(player.template CallFace<uint32_t>(kFace, kSlotFrame))) + " of " +
                    N(static_cast<int32_t>(player.template CallFace<uint32_t>(kFace, kSlotFrameCount))) + " until " +
                    N(static_cast<int32_t>(player.template CallFace<uint32_t>(kFace, kSlotGetPlayUntil))));
                show();
            }
            decoded += player->mFrame, ended += Holds("plays 0");
        });
    }
    fuzz::RequireOccurred(ctx, "a frame was decoded", decoded, 800);
    fuzz::RequireOccurred(ctx, "a movie was held", held, 200);
    fuzz::RequireOccurred(ctx, "a movie ended", ended, 100);
    fuzz::RequireOccurred(ctx, "a movie was drawn", drawn, 200);
    fuzz::RequireOccurred(ctx, "a movie fell behind", behind, 100);
}

// What is no movie, and a second movie after the first.
DIFF_TEST(TSWinReiaPlayer_Headers, 0x7413af)
{
    HoodStands stands;
    std::mt19937 rng(5);
    const Movie good = MakeMovie(rng);
    // A word of the header, and what it is made.
    const std::pair<size_t, uint32_t> kChanges[] = {{0, 0x46464953}, {1, 0},          {2, 0x61696553}, {3, 0x64616569},
                                                    {4, 0x17},       {4, 0},          {4, 0x18},       {4, 0x80000018},
                                                    {5, 0},          {5, 2},          {8, 7},          {9, 0xffffffff},
                                                    {9, 5000},       {6, 0},          {7, 0xffffffff}};
    for (const auto &[word, value] : kChanges) {
        if (word == 7) continue; // needs a buffer of 4 GB
        Movie movie = good;
        movie.SetWord(word, value);
        for (bool afterAnother : {false, true}) {
            ComparePlayers(ctx, "header word " + N(static_cast<int32_t>(word)) + " " + X(value), "at ", AsItIs,
                           [&](Subject<Player> &player, PlayerWorld &world) {
                               if (afterAnother) {
                                   player.template CallFace<void>(kFace, kSlotPlayData, static_cast<const void *>(good.bytes.data()),
                                                                  good.bytes.size());
                                   LogPlayer(*player.get(), world, good.bytes.data());
                               }
                               player.template CallFace<void>(kFace, kSlotPlayData, static_cast<const void *>(movie.bytes.data()),
                                                              movie.bytes.size());
                               LogPlayer(*player.get(), world, player->mPosition ? movie.bytes.data() : nullptr);
                           });
        }
    }
}

DIFF_TEST(TSWinReiaPlayer_Play, 0x7414cb)
{
    HoodStands stands;
    std::mt19937 rng(9);
    const Movie movie = MakeMovie(rng), another = MakeMovie(rng);
    const std::vector<Variant<PlayerWorld>> variants = {
        {"there", AsItIs},
        {"no resources", [](PlayerWorld &w) { w.haveResources = false; }},
        {"no record", [](PlayerWorld &w) { w.haveRecord = false; }},
        {"not read", [](PlayerWorld &w) { w.recordReads = false; }},
    };
    for (const auto &variant : variants) {
        ComparePlayers(ctx, "play, " + variant.name, "played", variant.tweak, [&](Subject<Player> &player, PlayerWorld &world) {
            const cGZPersistResourceKey key{kMovieType, 0x499db772, 0x8da3ade7, 3};
            for (const Movie *file : {&movie, &another, &movie}) {
                {
                    difftest::NotCounted quiet;
                    world.file = file->bytes;
                }
                Log("played " + N(player.template CallFace<bool>(kFace, kSlotPlay, &key)));
                LogPlayer(*player.get(), world, nullptr);
                world.counter += 2 * player->mFrameTime; // the next movie starts over
                Log("ticked " + N(player.template Call<bool>(kSlotTick, 0x123u)));
                LogPlayer(*player.get(), world, nullptr);
            }
            world.recordReads = false; // the movie that is on goes on
            Log("played " + N(player.template CallFace<bool>(kFace, kSlotPlay, &key)));
            LogPlayer(*player.get(), world, nullptr);
        });
    }
}
