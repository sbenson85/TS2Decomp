// Differential tests for three HIT audio classes: cHitTrackDataBlock and cHitControlGroup, which cHitMan makes (its own slots:
// audio_hit_man.cpp), and cHitFileNameToResKeyConverter. See hit_audio_resources.h for how the sides run.
//
// Narrowings:
// - 0xb2cd8f (control group constructor): the sound id (+0x08) of a new group is not compared: the image leaves it unset (its
//   stores 0xb2cd95 to 0xb2cdbc pass it over), ours clears it (DEVIATION(init)). The test sets it before reading it.
// - 0xb2e4bb (SetFileName): with no drive in the name, the name and the application's directory fit in the buffer and do not go
//   above the root: 0xb2e53c takes the buffer unset otherwise, ours keeps the name (DEVIATION(ub-fix)). The names are paths of
//   files that were opened.
#include "hit_audio_resources.h"

#include "audio/cHitControlGroup.h"
#include "audio/cHitFileNameToResKeyConverter.h"
#include "audio/cHitTrackDataBlock.h"

#include <array>

namespace {

using namespace hitfx;

const void *OurTrackDataTable() { return OurTable<cHitTrackDataBlock, 0>(); }
const void *OurConverterTable() { return OurTable<cHitFileNameToResKeyConverter, 0>(); }
template <uint32_t kOffset> const void *OurGroupTable() { return OurTable<cHitControlGroup, kOffset>(1); }
const vtpair::Entry kPairs[] = {
    {"cHitTrackDataBlock", cHitTrackDataBlock::kVTable, &OurTrackDataTable},
    {"cHitFileNameToResKeyConverter", cHitFileNameToResKeyConverter::kVTable, &OurConverterTable},
    {"cHitControlGroup", cHitControlGroup::kVTable, &OurGroupTable<0>},
    {"cHitControlGroup+4", cHitControlGroup::kSndVTable, &OurGroupTable<4>},
};
REGISTER_VT_PAIRS(kPairs);

enum : unsigned { kFileSystem, kSegment, kExtensions };

template <class T> T *At(uint32_t word) { return reinterpret_cast<T *>(uintptr_t(word)); }

// One interface asked for, the answer given back.
void Query(void *object, void *face, uint32_t riid)
{
    void *out = At<void>(kUntouched);
    const bool answered = CallSlot<bool>(face, 0, riid, &out);
    Ev(answered);
    Ev(P(out) == kUntouched ? kUntouched : P(out) - P(object));
    if (answered) Ev(CallSlot<uint32_t>(out, 2));
}

// ---- cHitTrackDataBlock ----

void LogBlock(const cHitTrackDataBlock *block, int side)
{
    LogVTable(block, 0, side, cHitTrackDataBlock::kVTable);
    Ev(uint32_t(block->mRefCount));
    Ev(block->mData != nullptr);
    Ev(block->mSize);
    propfx::LogText(block->mFileName.ToChar());
    Ev(uint32_t(block->mTracks.size()));
    for (const auto &[id, offset] : block->mTracks) {
        Ev(id);
        Ev(offset);
    }
}

const char *const kPaths[] = {
    "C:\\hit\\audio.hit", "d:\\a\\b.HIT", "C:\\Program Files\\The Sims\\Sound\\main.hit", "\\\\server\\share\\x.hit", "\\\\s\\t",
    "relative.hit",       "sub\\two.hit", "E:/slashes/y.hit",
};

// The application's directory, from the cached file system service (0x10f51c4).
struct AppDirectory {
    svcfx::Globals globals;
    AppDirectory() { globals.Set(0x10f51c4, &F(kFileSystem)); }
    static void SetUp(std::mt19937 &rng)
    {
        static const char *const kDirectories[] = {"C:\\Game\\", "D:\\The Sims 2\\TSBin", "C:\\"};
        F(kFileSystem).Set(4, "", kDirectories[rng() % std::size(kDirectories)]);
    }
};

} // namespace

// 0xb2cf79, 0xb2d1a6, 0xb2d2d9, 0xb2e29e, 0xb2e3e7, 0xb2d875, 0xb2e4a8, 0xb2d321, 0xb2e4bb with 0x9c5979, and the folded 0x41c390.
DIFF_TEST(HitTrackDataBlock_Slots, 0xb2cf79)
{
    CheckSlots(ctx, cHitTrackDataBlock::kVTable,
               {{0, 0xb2e29e}, {2, 0xb2e3e7}, {3, 0x46390}, {4, 0x147770}, {5, 0xb2d875}, {6, 0x41c390}, {7, 0xb2e4a8}, {8, 0xb2d321},
                {9, 0xb2d2d9}, {10, 0xb2e4bb}});
    Heap heap(ctx);
    const CurrentDirectory current;
    const AppDirectory application;
    static const uint8_t kBytes[4] = {};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        Compare(ctx, "track data", seed, [&](int side) {
            std::mt19937 rng(seed);
            AppDirectory::SetUp(rng);
            void *const memory = RawBlock(sizeof(cHitTrackDataBlock));
            auto *const block = static_cast<cHitTrackDataBlock *>(memory);
            if (side) ::new (memory) cHitTrackDataBlock;
            else Ev(ctx.Original<void *(__thiscall *)(void *)>(0xb2cf79)(memory) == nullptr);
            if (side) Ev(0);
            LogBlock(block, side);
            Ev(CallSlot<uint32_t>(block, 1));
            for (int step = 0; step < 16; ++step) {
                const unsigned operation = rng() % 7;
                Ev(operation);
                switch (operation) {
                case 0: Query(block, block, std::array{1u, 0x9b82eae7u, 0x9b82eae6u, 0u}[rng() % 4]); break;
                case 1:
                    Ev(CallSlot<uint32_t>(block, 1));
                    Ev(CallSlot<uint32_t>(block, 2));
                    break;
                case 2: {
                    const uint32_t size = rng();
                    Ev(CallSlot<bool>(block, 7, rng() % 4 ? kBytes : nullptr, size));
                    Ev(CallSlot<const void *>(block, 3) == block->mData);
                    Ev(CallSlot<uint32_t>(block, 4));
                    break;
                }
                case 3:
                case 4: Ev(CallSlot<bool>(block, 8, uint32_t(rng() % 6), uint32_t(rng()))); break;
                case 5: {
                    uint32_t offset = kUntouched;
                    Ev(CallSlot<bool>(block, 5, uint32_t(rng() % 6), &offset));
                    Ev(offset);
                    break;
                }
                case 6: {
                    const cRZString name(kPaths[rng() % std::size(kPaths)]);
                    CallSlot<void>(block, 10, static_cast<const cIGZString *>(&name));
                    cRZString out("before");
                    CallSlot<void>(block, 6, static_cast<cIGZString *>(&out));
                    propfx::LogText(out.ToChar());
                    break;
                }
                }
                LogBlock(block, side);
            }
            Ev(CallSlot<uint32_t>(block, 2));
        });
    }
}

// 0x9c5979
DIFF_TEST(HitTrackDataBlock_AppDirectory, 0x9c5979)
{
    Heap heap(ctx);
    const AppDirectory application;
    for (uint32_t seed = 0; seed < 12; ++seed) {
        Compare(ctx, "application directory", seed, [&](int side) {
            std::mt19937 rng(seed);
            AppDirectory::SetUp(rng);
            cRZString out("what was there before, longer than the string's own bytes");
            (side ? &GetAppDirectory : ctx.Original<void(__cdecl *)(cRZString &)>(0x9c5979))(out);
            propfx::LogText(out.ToChar());
        });
    }
}

// ---- cHitControlGroup ----

namespace {

void LogGroup(const cHitControlGroup *group, int side)
{
    LogVTable(group, 0, side, cHitControlGroup::kVTable);
    LogVTable(group, 4, side, cHitControlGroup::kSndVTable);
    Ev(uint32_t(group->mRefCount));
    Ev(uint32_t(group->mGroupId));
    Ev(group->mVolume);
    Ev(uint32_t(group->mNumbers.size()));
    for (const int32_t number : group->mNumbers) Ev(uint32_t(number));
    propfx::LogText(group->mName.ToChar());
}

constexpr Slot kGroupSlots[] = {
    {6, 3, 'b'},  {7, 2, 'b'},  {8, 1, 'w'},  {9, 1, 'b'},  {10, 2, 'b'}, {11, 4, 'b'}, {12, 1, 'b'}, {13, 3, 'b'},
    {14, 3, 'b'}, {15, 1, 'v'}, {16, 1, 'w'}, {17, 3, 'v'}, {18, 3, 'v'}, {19, 3, 'b'}, {20, 6, 'v'}, {21, 6, 'b'},
    {22, 1, 'v'}, {23, 1, 'v'}, {24, 1, 'b'}, {25, 1, 'v'}, {26, 1, 'b'}, {27, 1, 'b'}, {28, 0, 'b'}, {29, 0, 'w'},
};
constexpr Slot kSoundSlots[] = {
    {13, 1, 'v'}, {12, 0, 'w'}, {3, 0, 'b'},  {4, 0, 'b'},  {5, 4, 'b'},  {6, 3, 'b'},  {7, 0, 'b'},  {8, 0, 'b'},  {9, 0, 'b'},
    {10, 0, 'b'}, {11, 0, 'w'}, {14, 0, 'b'}, {15, 0, 'b'}, {16, 0, 'b'}, {17, 1, 'b'}, {18, 0, 'b'}, {19, 0, 'b'}, {20, 0, 'w'},
    {21, 1, 'b'}, {20, 0, 'w'}, {22, 4, 'b'}, {23, 0, 'b'}, {24, 0, 'w'}, {25, 1, 'b'}, {26, 0, 'w'}, {27, 1, 'b'}, {28, 0, 'w'},
    {29, 2, 'b'}, {30, 2, 'b'}, {31, 0, 'w'}, {32, 1, 'v'}, {35, 3, 'b'}, {36, 2, 'b'},
};

} // namespace

// 0xb2cd8f, 0xb2cfb4, 0xb2d1d7, 0xb2e181, 0xb2e3b1, 0xb2d397, 0xb2e3ab, 0xb2e587, the folded 0x96a874 and 0x15e520, and the
// constant answers of both faces.
DIFF_TEST(HitControlGroup_Slots, 0xb2cd8f)
{
    CheckSlots(ctx, cHitControlGroup::kVTable, {{0, 0xb2e181}, {1, 0x15e520}, {2, 0xb2e3b1}, {3, 0xb2d397}, {4, 0x1c04e0}, {5, 0xb2d1d7},
                {14, 0x147a70}, {16, 0xb2e3ab}, {21, 0x147490}});
    CheckSlots(ctx, cHitControlGroup::kSndVTable, {{0, 0xb2e1b3}, {33, 0xb2e587}, {34, 0x96a874}});
    Heap heap(ctx);
    for (uint32_t seed = 0; seed < 150; ++seed) {
        Compare(ctx, "control group", seed, [&](int side) {
            std::mt19937 rng(seed);
            void *const memory = RawBlock(sizeof(cHitControlGroup));
            const auto id = int32_t(rng());
            if (side) ::new (memory) cHitControlGroup(id);
            else ctx.Original<void *(__thiscall *)(void *, int32_t)>(0xb2cd8f)(memory, id);
            auto *const group = static_cast<cHitControlGroup *>(memory);
            void *const sound = CallSlot<void *>(group, 4);
            Ev(P(sound) - P(group));
            LogGroup(group, side);
            Ev(CallSlot<uint32_t>(group, 1));
            Ev(CallSlot<uint32_t>(sound, 1));
            for (int step = 0; step < 10; ++step) {
                const unsigned operation = rng() % 6;
                void *const face = rng() % 2 ? sound : static_cast<void *>(group);
                Ev(operation);
                switch (operation) {
                case 0: Query(group, face, std::array{1u, 0xfb1c0050u, 0x206077d2u, 0u}[rng() % 4]); break;
                case 1:
                    Ev(CallSlot<uint32_t>(face, 1));
                    Ev(CallSlot<uint32_t>(face, 2));
                    break;
                case 2: CallSlot<void>(group, 3, int32_t(rng() % 5) - 2); break;
                case 3: CallPlainSlots(group, kGroupSlots, rng); break;
                case 4: CallPlainSlots(sound, kSoundSlots, rng); break;
                case 5: {
                    static const char *const kNames[] = {"", "music", "a group's name longer than the string's own bytes"};
                    const cRZString name(kNames[rng() % 3]);
                    Ev(CallSlot<bool>(sound, 33, static_cast<const cIGZString *>(&name)));
                    cRZString out("before");
                    Ev(CallSlot<bool>(sound, 34, static_cast<cIGZString *>(&out)));
                    propfx::LogText(out.ToChar());
                    break;
                }
                }
                LogGroup(group, side);
            }
            Ev(CallSlot<uint32_t>(group, 2));
            Ev(CallSlot<uint32_t>(sound, 2));
        });
    }
}

// ---- cHitFileNameToResKeyConverter ----

namespace {

const char *const kFileNames[] = {
    "music.mp3",
    "abcdef01.mp3",
    "ABCDEF01.xa",
    "name_0012abcd.wav",
    "0012abcd_name.wav",
    "12345678abcdef09.xa",
    "00000000.mp3",
    "name00000000.mp3",
    "00000000name.mp3",
    "1234567.mp3",
    "g1234567.mp3",
    "1234567g.mp3",
    "0x123456.mp3",
    "123456780x123456.mp3",
    "C:\\Sounds\\ffffffff.MP3",
    "C:\\Sounds\\two.dots.8badf00d.xa",
    "C:\\deadbeef\\Short.wav",
    "C:\\Sounds\\noextension",
    "Sub\\MiXeD cAsE name.mp3",
    ".mp3",
};

uint32_t ExtensionType(Obj *, uint32_t *a)
{
    const std::string extension = At<const cIGZString>(a[0])->ToChar();
    propfx::LogText(extension.c_str());
    if (extension.empty() || extension == ".wav") return 0x5500;
    *At<uint32_t>(a[1]) = uint32_t(extension.size()) * 0x01010101u + uint8_t(extension[1]);
    return 0x5501;
}

} // namespace

// 0xb2a7f6, 0xb2a951, 0xb2a994, 0xb2aeab, 0xb2afec, 0xb2b0a5, 0xb2b268 and the folded 0x234055.
DIFF_TEST(HitFileNameToResKeyConverter_Slots, 0xb2a7f6)
{
    CheckSlots(ctx, cHitFileNameToResKeyConverter::kVTable,
               {{0, 0x234055}, {1, 0x148fb0}, {2, 0x1f6db0}, {3, 0x1f6b00}, {4, 0xb2aeab}, {5, 0x147110}, {6, 0xb2a994}, {7, 0xb2afec},
                {8, 0xb2b0a5}, {9, 0xb2b268}});
    Heap heap(ctx);
    const CurrentDirectory current;
    for (uint32_t seed = 0; seed < std::size(kFileNames) * 6; ++seed) {
        Compare(ctx, "converter", seed, [&](int side) {
            std::mt19937 rng(seed);
            void *const memory = RawBlock(sizeof(cHitFileNameToResKeyConverter));
            Ev((side ? cHitFileNameToResKeyConverterAdapters::Construct(memory, nullptr)
                     : ctx.Original<void *(__thiscall *)(void *)>(0xb2a7f6)(memory)) == memory);
            auto *const converter = static_cast<cHitFileNameToResKeyConverter *>(memory);
            LogVTable(converter, 0, side, cHitFileNameToResKeyConverter::kVTable);
            Ev(converter->mRefCount);
            Ev(CallSlot<uint32_t>(converter, 1));
            Query(converter, converter, std::array{1u, 0x489b753du, 0x489b753cu, 0u}[rng() % 4]);
            Ev(CallSlot<uint32_t>(converter, 1));

            const cRZString text(kFileNames[seed % std::size(kFileNames)]);
            const cIGZString *const name = &text;
            F(kSegment).Set(12, "", rng() % 5 ? static_cast<const void *>(&F(kExtensions)) : nullptr);
            F(kSegment).Set(11, "", uint32_t(rng()));
            F(kExtensions).Set(4, "xx", 0, &ExtensionType);
            Ev(CallSlot<bool>(converter, 3, name, &F(kSegment)));
            Ev(CallSlot<bool>(converter, 7, name));
            Ev(CallSlot<bool>(converter, 8, name));
            const uint64_t id = CallSlot<uint64_t>(converter, 9, name);
            Ev(uint32_t(id));
            Ev(uint32_t(id >> 32));
            cGZPersistResourceKey key{kUntouched, kUntouched, kUntouched, kUntouched};
            Ev(CallSlot<bool>(converter, 4, name, &key, &F(kSegment)));
            LogKey(key);
            CallPlainSlots(converter, {{5, 4, 'b'}}, rng);

            Ev(CallSlot<uint32_t>(converter, 2));
            Ev(CallSlot<uint32_t>(converter, 2));
        });
    }
}
