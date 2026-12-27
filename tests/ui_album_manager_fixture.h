#pragma once
// What the nTSUI::cAlbumManager tests share (tests/ui_album_manager.cpp, ui_album_manager_messages.cpp,
// ui_album_manager_images.cpp), over the recording fakes of tests/ts_services_fixture.h: the object on three sides, its
// capture, and the stand-ins for everything that touches the disk, the string tables or the options. A stand-in runs for
// the original and for ours, logs its arguments as text and answers from the case's Files.
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "app/AppInit.h"
#include "rz/DirectoryScan.h"
#include "rz/PathFileOps.h"
#include "rz/cRZFile.h"
#include "rz/cRZString.h"
#include "rz/cRZTextFile.h"
#include "ts/TSNeighborhoodPaths.h"
#include "ts/cTSString.h"
#include "ui/cAlbumManager.h"
#include "ui/cTSWinProcViewStoryAlbum.h"

#include <windows.h>

#include <direct.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace album_fixture {

using nTSUI::cAlbumManager;
using nTSUI::cAlbumManagerAdapters;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;

constexpr int kSides = 3;

struct File {
    std::string name;
    uint32_t kind;
};

// What the file stand-ins answer in a case.
struct Files {
    uint32_t openFails = 0; // bit i: the i-th file opened refuses
    uint32_t exists = 0;    // bit i: the i-th path asked about exists
    bool hasStorytellingPath = true;
    std::vector<File> images;
    std::vector<File> albums;
    std::vector<std::string> lines;
};
inline Files gNoFiles;
inline Files *gFiles = &gNoFiles;

inline const uint8_t *gObject; // the object under test
inline unsigned gExistsCalls, gOpenCalls;
inline size_t gNextLine;
inline const void *gOpenFile;

// Before a case's side: fresh fakes and stand-ins.
inline void ResetSide()
{
    svcfx::ResetAll();
    gExistsCalls = gOpenCalls = 0;
    gNextLine = 0;
    gOpenFile = nullptr;
}

inline void EvChars(const char *text)
{
    if (!text) return Ev(0xffffffff);
    const size_t length = std::strlen(text);
    Ev(uint32_t(length));
    for (size_t i = 0; i < length; i += 4) {
        uint32_t word = 0;
        std::memcpy(&word, text + i, length - i < 4 ? length - i : 4);
        Ev(word);
    }
}
inline void EvText(const cIGZString *text) { EvChars(text ? text->ToChar() : nullptr); }

constexpr uint32_t kMark = 0x5a000000; // | which stand-in: the log's entry for one of its calls

inline void WriteOut(uint32_t where, unsigned fake)
{
    ++F(fake).refs;
    void *const pointer = &F(fake);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(where)), &pointer, sizeof(pointer));
}

inline uint32_t Tag(uint32_t word)
{
    if (!word) return 0;
    for (unsigned i = 0; i < svcfx::kFakes; ++i)
        if (word == P(&F(i))) return 0x200 + i;
    return 0xfffffffe;
}
inline uint32_t TagOf(const void *pointer) { return Tag(P(pointer)); }

inline const void *If(bool present, unsigned fake) { return present ? &F(fake) : nullptr; }

// ---- the stand-ins ----

inline bool __cdecl StandPathExists(const cIGZString &path)
{
    Ev(kMark | 1);
    EvText(&path);
    return gFiles->exists >> gExistsCalls++ & 1;
}
inline bool __cdecl StandPathDelete(const cIGZString *path)
{
    Ev(kMark | 2);
    EvText(path);
    return true;
}
inline bool __cdecl StandSetAttributes(const cIGZString *path, uint32_t mask, bool enable)
{
    Ev(kMark | 3);
    EvText(path);
    Ev(mask);
    Ev(enable);
    return true;
}
inline bool __cdecl StandCreateOrTouch(const cIGZString *path, bool truncate)
{
    Ev(kMark | 4);
    EvText(path);
    Ev(truncate);
    return true;
}
inline bool __cdecl StandCopyPath(const cIGZString &from, const cIGZString &to, uint8_t overwrite)
{
    Ev(kMark | 5);
    EvText(&from);
    EvText(&to);
    Ev(overwrite);
    return true;
}
inline bool __fastcall StandOpen(cRZFile *file, void *, uint32_t access, uint32_t creation, uint32_t sharing)
{
    Ev(kMark | 6);
    EvText(&file->mPath);
    Ev(access);
    Ev(creation);
    Ev(sharing);
    gOpenFile = file;
    return !(gFiles->openFails >> gOpenCalls++ & 1);
}
inline bool __fastcall StandClose(cRZFile *file, void *)
{
    Ev(kMark | 7);
    Ev(file == gOpenFile);
    return true;
}
inline bool __fastcall StandReadLine(cRZTextFile *file, void *, cIGZString &out)
{
    Ev(kMark | 8);
    Ev(file == gOpenFile);
    if (gNextLine == gFiles->lines.size()) {
        gNextLine = 0; // the next file has the same lines
        return false;
    }
    out.FromChar(gFiles->lines[gNextLine++].c_str());
    return true;
}
inline bool __fastcall StandWriteLine(cRZTextFile *file, void *, const char *text, uint32_t length)
{
    Ev(kMark | 9);
    Ev(file == gOpenFile);
    Ev(length);
    EvChars(text);
    return true;
}
inline bool __cdecl StandOptionText(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    Ev(kMark | 10);
    Ev(id);
    Ev(a);
    Ev(b);
    Ev(uint32_t(mask));
    out->FromChar("C:/Users/a player/Documents/Storytelling/");
    return true;
}
inline bool __cdecl StandStorytellingPath(const cIGZString *name, cIGZString *out, bool userData, int32_t mask)
{
    Ev(kMark | 11);
    EvText(name);
    Ev(userData);
    Ev(uint32_t(mask));
    if (!gFiles->hasStorytellingPath) return false;
    out->FromChar("C:/target/N002/Storytelling/");
    return true;
}
inline cTSString *__fastcall StandTableText(cTSString *self, void *, uint16_t table, uint16_t entry, uint32_t group, uint32_t type)
{
    Ev(kMark | 12);
    Ev(table);
    Ev(entry);
    Ev(group);
    Ev(type);
    ::new (static_cast<void *>(&self->mString)) cRZString("Table text of an album for \"%s\", too long for the buffer");
    self->mString.mString += std::to_string(table * 1000 + entry);
    return self;
}
inline bool __fastcall StandScan(DirectoryScan *scan, void *)
{
    Ev(kMark | 15);
    EvText(&scan->mDirectory);
    EvText(&scan->mPattern);
    scan->mEntries.clear();
    const std::vector<File> &files = scan->mPattern.mString == "*.jpg" ? gFiles->images : gFiles->albums;
    for (const File &file : files) {
        scan->mEntries.emplace_back(scan);
        scan->mEntries.back().mName.mString = file.name;
        scan->mEntries.back().mKind = file.kind;
    }
    scan->mCount = uint32_t(files.size());
    scan->mCursorIndex = -1;
    return !files.empty();
}

inline bool __cdecl StandMovePath(const cIGZString &from, const cIGZString &to)
{
    Ev(kMark | 16);
    EvText(&from);
    EvText(&to);
    return true;
}
inline bool __fastcall StandSetLength(cRZFile *file, void *, uint32_t length)
{
    Ev(kMark | 17);
    Ev(file == gOpenFile);
    Ev(length);
    return true;
}

// The image's cRZFileName completes a relative path (AlbumIdFromFilename is given a bare name) with the CRT's _getdrive and
// _getdcwd: its two calls go to the host's, so both sides see the process's own current directory.
struct HostDirectory {
    static constexpr uint32_t kSites[] = {0x1c16c8, 0x1c16f2};
    uint8_t saved[2][5];

    static void Call(uint8_t *site, uintptr_t target)
    {
        DWORD old;
        VirtualProtect(site, 5, PAGE_EXECUTE_READWRITE, &old);
        const int32_t distance = int32_t(target - (reinterpret_cast<uintptr_t>(site) + 5));
        site[0] = 0xe8;
        std::memcpy(site + 1, &distance, 4);
        FlushInstructionCache(GetCurrentProcess(), site, 5);
    }
    HostDirectory()
    {
        for (int i = 0; i < 2; ++i) std::memcpy(saved[i], GameAddress<uint8_t>(kSites[i]), 5);
        Call(GameAddress<uint8_t>(kSites[0]), reinterpret_cast<uintptr_t>(&::_getdrive));
        Call(GameAddress<uint8_t>(kSites[1]), reinterpret_cast<uintptr_t>(&::_getdcwd));
    }
    ~HostDirectory()
    {
        for (int i = 0; i < 2; ++i) std::memcpy(GameAddress<uint8_t>(kSites[i]), saved[i], 5);
    }
};

// The original's four strings of the neighbourhood kinds' letters, which its static initialisers would have built.
struct KindLetters {
    struct Letter {
        uint32_t rva;
        const char *text;
    };
    static constexpr Letter kLetters[] = {{0x10de738, "t"}, {0x10de758, "f"}, {0x10de778, "m"}, {0x10de798, "n"}};
    alignas(4) uint8_t saved[4][sizeof(cRZString)];

    KindLetters()
    {
        for (int i = 0; i < 4; ++i) {
            void *const cell = GameAddress<void>(kLetters[i].rva);
            std::memcpy(saved[i], cell, sizeof(cRZString));
            ::new (cell) cRZString(kLetters[i].text);
        }
    }
    ~KindLetters()
    {
        for (int i = 0; i < 4; ++i) {
            auto *const cell = GameAddress<cRZString>(kLetters[i].rva);
            cell->~cRZString();
            std::memcpy(static_cast<void *>(cell), saved[i], sizeof(cRZString));
        }
    }
};

inline void *__cdecl GameNew(size_t size) { return ::operator new(size); }
inline void __cdecl GameDelete(void *block, size_t) { ::operator delete(block); }

// The image with all of that in place.
struct World {
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    HostDirectory directory;
    KindLetters letters;
    shape::CodePatch gameNew{0x824632, reinterpret_cast<const void *>(&GameNew)};
    shape::CodePatch gameDelete{0x824624, reinterpret_cast<const void *>(&GameDelete)};
    shape::StandIn pathExists{0x1c1242, &cRZFile::PathExists, &StandPathExists};
    shape::StandIn pathDelete{0x1c2e25, &PathDelete, &StandPathDelete};
    shape::StandIn setAttributes{0x1c3505, &PathSetAttributes, &StandSetAttributes};
    shape::StandIn createOrTouch{0x1c116e, &PathCreateOrTouch, &StandCreateOrTouch};
    shape::StandIn copyPath{0x1c0ff8, &cRZFile::CopyPath, &StandCopyPath};
    shape::StandIn open{0x1c285d, shape::OurVirtualBody<cRZFile>(&cRZFile::Open), &StandOpen};
    shape::StandIn openText{0x1c401a, shape::OurVirtualBody<cRZTextFile>(&cRZTextFile::Open), &StandOpen};
    shape::StandIn close{0x1c0faa, shape::OurVirtualBody<cRZFile>(&cRZFile::Close), &StandClose};
    shape::StandIn readLine{0x1c408f, static_cast<bool (cRZTextFile::*)(cIGZString &)>(&cRZTextFile::ReadLine),
                            &StandReadLine};
    shape::StandIn writeLine{0x1c4347, &cRZTextFile::WriteLine, &StandWriteLine};
    shape::StandIn optionText{0x1d0c00, &appinit::GetAppOptionText, &StandOptionText};
    shape::StandIn storytellingPath{0xc0b3c0, &BuildNeighborhoodStorytellingPath, &StandStorytellingPath};
    shape::StandIn tableText{
        0x1d0e90, static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(&cTSString::Construct),
        &StandTableText};
    shape::StandIn scan{0x1c5896, &DirectoryScan::Scan, &StandScan};
    shape::StandIn movePath{0x1c2f48, &cRZFile::MovePath, &StandMovePath};
    shape::StandIn setLength{0x1c3717, shape::OurVirtualBody<cRZFile>(&cRZFile::SetLength), &StandSetLength};

    World() = default;
    World(const World &) = delete;
    World &operator=(const World &) = delete;
    ~World() { gFiles = &gNoFiles; }
};

// ---- the object ----

struct Box {
    alignas(8) uint8_t bytes[sizeof(cAlbumManager)];
};

inline constexpr uint32_t kFaces[] = {0, 8, 0xc, 0x10};
inline constexpr uint32_t kGameTables[] = {cAlbumManager::kOriginalVTable, cAlbumManager::kOriginalAlbumVTable,
                                    cAlbumManager::kOriginalTargetVTable, cAlbumManager::kOriginalContainerVTable};

// Builds the object in `storage`: our class; sides 0 and 1 get the game's vtables.
inline cAlbumManager *Make(void *storage, int side)
{
    std::memset(storage, 0, sizeof(cAlbumManager));
    auto *const object = ::new (storage) cAlbumManager;
    if (side < 2) {
        for (unsigned f = 0; f < std::size(kFaces); ++f) {
            void *const table = GameAddress<void>(kGameTables[f]);
            std::memcpy(static_cast<uint8_t *>(storage) + kFaces[f], &table, 4);
        }
    }
    gObject = static_cast<uint8_t *>(storage);
    return object;
}

inline void CaptureText(Blob &b, const cRZString &text)
{
    b.push_back(uint32_t(text.mString.size()));
    b.insert(b.end(), text.mString.begin(), text.mString.end());
    b.push_back(text.mRefCount);
}

inline void CaptureObject(Blob &b, const cAlbumManager &m)
{
    auto word = [&](uint32_t offset) { return vtpair::WordAt(&m, offset); };
    b.push_back(uint32_t(m.mRefCount));
    b.push_back(m.mUnidentified14);
    b.push_back(uint32_t(m.mUnidentified18.size()));
    for (uint32_t offset : {0x20, 0x24, 0x28, 0x68, 0x6c, 0x70, 0xb4, 0xb8, 0xbc, 0xc0, 0xc4, 0xc8, 0xf8, 0x144})
        b.push_back(Tag(word(offset)));
    b.push_back(uint32_t(m.mUnidentified2c.size()));
    b.push_back(uint32_t(m.mUnidentified2c.capacity()));
    b.push_back(uint32_t(m.mUnidentified38.size()));
    b.push_back(uint32_t(m.mUnidentified38.capacity()));
    b.push_back(m.mUnidentified44);
    CaptureText(b, m.mUnidentified48);
    CaptureText(b, m.mUserDirectory);
    CaptureText(b, m.mNeighborhoodDirectory);
    CaptureText(b, m.mCapturedFile);
    CaptureText(b, m.mLotName);
    CaptureText(b, m.mFamilyName);
    b.push_back(m.mCaptureActive);
    b.push_back(m.mPictureInProgress);
    b.push_back(m.mCaptureMode);
    b.push_back(uint32_t(m.mCaptureArgument));
    b.push_back(m.mLotNumber);
    b.push_back(m.mSelectedContextId);
    b.push_back(uint32_t(m.mMessageIds.size()));
    for (uint32_t id : m.mMessageIds) b.push_back(id);
    b.push_back(m.mCameraHelpShown);
    b.push_back(m.mNeighborhoodMessageShown);
    b.push_back(m.mLotMessageShown);
}

inline void CaptureEffects(Blob &b)
{
    b.push_back(uint32_t(svcfx::gEv.size()));
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    svcfx::gEv.clear();
    for (unsigned i = 0; i < svcfx::kFakes; ++i) b.push_back(uint32_t(F(i).refs));
}

inline void Compare(difftest::Context &ctx, const Blob *sides, int count, const char *what, uint32_t seed)
{
    for (int side = 1; side < count; ++side)
        svcfx::Same(ctx, sides[0], sides[side], what, seed * 10 + uint32_t(side));
}

template <class T> void Hold(cRZAutoRefCount<T> &member, unsigned fake) { member = reinterpret_cast<T *>(&F(fake)); }

struct Slot {
    uint32_t rva, face, index;
};
inline constexpr Slot kSlots[] = {
    {0x60b1b0, 0, 0},  {0x60aa89, 0, 3},  {0x608e4d, 0, 6},  {0x60cb43, 8, 5},  {0x6094ae, 8, 8},  {0x609967, 8, 9},
    {0x60c38a, 8, 10}, {0x608e6f, 8, 13}, {0x60d70e, 8, 14}, {0x60a85c, 8, 15}, {0x60ce0d, 8, 16}, {0x60aff1, 8, 18},
    {0x609486, 8, 19}, {0x60a94d, 8, 20}, {0x60a92c, 8, 21}, {0x60b205, 0x10, 5}, {0x60cffe, 0, 4},
    {0x60993f, 8, 23}, {0x609ae3, 0xc, 3},
    // Folded bodies, inline in our class and not hooked.
    {0x237d60, 8, 3},  {0x4e4420, 8, 4},  {0x254bb0, 8, 6},  {0x2309ea, 8, 7},  {0x24bdb0, 8, 17}, {0x156180, 8, 22},
};

inline uint32_t FaceOf(uint32_t rva)
{
    for (const Slot &slot : kSlots)
        if (slot.rva == rva) return slot.face;
    return 0;
}

inline void *OurSlot(uint32_t face, uint32_t index)
{
    const uint32_t table = vtpair::WordAt(gObject + face, 0);
    return reinterpret_cast<void *>(uintptr_t(vtpair::WordAt(reinterpret_cast<const void *>(uintptr_t(table)), index * 4)));
}

template <class Fn> Fn Target(difftest::Context &ctx, int side, uint32_t rva, const void *ours)
{
    if (side == 0) return ctx.Original<Fn>(rva);
    if (side == 2) {
        for (const Slot &slot : kSlots)
            if (slot.rva == rva) return reinterpret_cast<Fn>(OurSlot(slot.face, slot.index));
    }
    return reinterpret_cast<Fn>(const_cast<void *>(ours));
}

// Calls the function at `rva` (side 0), its adapter (side 1) or our vtable's slot (side 2) on the face it belongs to.
template <class R, class... A>
R Call(difftest::Context &ctx, cAlbumManager &m, int side, uint32_t rva, const void *ours, A... arguments)
{
    using Fn = R(__thiscall *)(void *, A...);
    return Target<Fn>(ctx, side, rva, ours)(reinterpret_cast<uint8_t *>(&m) + FaceOf(rva), arguments...);
}
#define ALBUM_CALL(R, rva, name, ...)                                                                                 \
    Call<R>(ctx, m, side, rva, reinterpret_cast<const void *>(&cAlbumManagerAdapters::name), ##__VA_ARGS__)

// The same for a member that is not virtual: sides 1 and 2 run ours.
template <class R, class Ours, class... A>
R CallMember(difftest::Context &ctx, cAlbumManager &m, int side, uint32_t rva, Ours ours, A... arguments)
{
    using Fn = R(__thiscall *)(void *, A...);
    return (side == 0 ? ctx.Original<Fn>(rva) : reinterpret_cast<Fn>(shape::MemberCode(ours)))(&m, arguments...);
}
#define ALBUM_MEMBER(R, rva, name, ...) CallMember<R>(ctx, m, side, rva, &cAlbumManager::name, ##__VA_ARGS__)

// The body our vtable of the face at `face` has in slot `index`, for a StandIn (inside a World: it makes a manager).
inline void *OurFaceBody(uint32_t face, uint32_t index)
{
    Box box;
    cAlbumManager *const m = Make(box.bytes, 2);
    void *const body = OurSlot(face, index);
    m->cAlbumManager::~cAlbumManager();
    return body;
}

// A flag as a caller may push it: only the low byte is the flag.
inline uint32_t PushedFlag(std::mt19937 &rng, bool flag) { return uint32_t(rng()) << 8 | uint32_t(flag); }

// The common shape: for each case and side `configure(rng)` draws the answers and builds the fakes, `prepare(m, rng)` sets the
// object's members, `act(ctx, m, side, rng, blob)` runs the function; then the sides are compared, the blocks left live too.
template <class Configure, class Prepare, class Act>
void RunSides(difftest::Context &ctx, const char *what, uint32_t cases, Configure configure, Prepare prepare, Act act)
{
    for (uint32_t seed = 0; seed < cases; ++seed) {
        Blob blobs[kSides];
        for (int side = 0; side < kSides; ++side) {
            std::mt19937 rng(seed * 2654435761u + 41);
            ResetSide();
            configure(rng);
            Box box;
            cAlbumManager *const m = Make(box.bytes, side);
            m->mNeighborhoodDirectory.mString = "C:/hood/N001/Storytelling/";
            prepare(*m, rng);
            svcfx::gEv.clear();
            Blob &b = blobs[side];
            b.reserve(4096); // before counting: the blocks the call leaves live are the code's own
            {
                difftest::AllocationCounter allocations;
                act(ctx, *m, side, rng, b);
                const uint32_t blocks = uint32_t(allocations.Blocks());
                b.push_back(blocks);
            }
            CaptureEffects(b);
            CaptureObject(b, *m);
            m->cAlbumManager::~cAlbumManager();
        }
        Compare(ctx, blobs, kSides, what, seed);
    }
}

// The same for a free function: the original and ours, `act(ours, rng, blob)`.
template <class Configure, class Act>
void RunBoth(difftest::Context &ctx, const char *what, uint32_t cases, Configure configure, Act act)
{
    for (uint32_t seed = 0; seed < cases; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed * 2654435761u + 43);
            ResetSide();
            configure(rng);
            svcfx::gEv.clear();
            blobs[side].reserve(4096);
            {
                difftest::AllocationCounter allocations;
                act(side == 1, rng, blobs[side]);
                const uint32_t blocks = uint32_t(allocations.Blocks());
                blobs[side].push_back(blocks);
            }
            CaptureEffects(blobs[side]);
        }
        Compare(ctx, blobs, 2, what, seed);
    }
}

} // namespace album_fixture
