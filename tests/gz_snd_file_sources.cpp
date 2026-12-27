// Differential tests for the sound data sources that read files (lane 261225zr): cGZWave (factory 0xb22391, vtable 0xe812fc)
// and cWaveXA (factory 0xb223a7, vtable 0xe81360).
//
// Each side's object comes from its class's factory and is driven through its own vtable with the same random calls, up to
// the call that deletes it. cGZWave reads real files in the sandbox through the real multimedia library, whose functions are
// logged and fail on a roll; cWaveXA reads files that the test keeps in memory behind the four Win32 functions it calls.
// Compared after every call: the result, the samples, the library calls, the object's bytes, and the blocks left on the heap.
// The game's new gives zeroes here, which is what ours has for the members that the constructors don't set.
//
// Narrowed:
// 0xb28435: the samples aren't read after an Open or a Rewind that failed, nor from a file with fewer than the library says (the
//   original never returns). GZWave_Truncated checks ours alone.
// 0xb280c7: the pointer to the samples that Lock has deleted is taken from the original's object, which would delete them again.
//   GZWave_Truncated checks that ours isn't locked.
// 0xb28096: Lock isn't called while the source is locked (the original leaks).
// 0xb283e7: the last two bytes of cGZWave's format aren't compared: nothing sets them.
// 0xb28336: what an .xa file that ends in its format doesn't give is zeroes (the original takes it from the stack).
// 0xb27ba4, 0xb27dc0: a block's predictor stays within 0..3 (ours wraps a larger one, the original reads past its tables).
#include "gz_snd_sources_fx.h"

#include "audio/SoundFileImports.h"
#include "audio/cGZWave.h"
#include "audio/cWaveXA.h"

#include <windows.h>

#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")

#include <string>

namespace {

// The same, with the functions that close a file: the sample has none, but shouldn't end the run when it tries.
template <class T> const void *OwnFileTable()
{
    const Cell<void *> closeWave(0xd9a640), closeFile(0xd9a17c);
    *closeWave.at = reinterpret_cast<void *>(static_cast<MMRESULT(WINAPI *)(HMMIO, UINT)>([](HMMIO, UINT) { return MMRESULT(0); }));
    *closeFile.at = reinterpret_cast<void *>(static_cast<BOOL(WINAPI *)(HANDLE)>([](HANDLE) { return TRUE; }));
    return OwnTable<T>();
}
const vtpair::Entry kPairs[] = {
    {"cGZWave", cGZWave::kVTable, &OwnFileTable<cGZWave>},
    {"cWaveXA", cWaveXA::kVTable, &OwnFileTable<cWaveXA>},
};
REGISTER_VT_PAIRS(kPairs);

using Bytes = std::vector<uint8_t>;
void Add(Bytes &bytes, const void *data, size_t size)
{
    bytes.insert(bytes.end(), static_cast<const uint8_t *>(data), static_cast<const uint8_t *>(data) + size);
}
void AddWord(Bytes &bytes, uint32_t value) { Add(bytes, &value, 4); }
void AddRandom(Bytes &bytes, uint32_t size)
{
    for (uint32_t i = 0; i < size; ++i) bytes.push_back(uint8_t(gRng()));
}

void SetName(void *source, const char *name) { Log({CallSlot<bool>(source, 4, name)}); }
void LogName(void *source)
{
    cRZString name("before");
    Log({CallSlot<bool>(source, 5, static_cast<cIGZString *>(&name)), Hash(name.mString.c_str())});
}

// ---- the multimedia library ----

uint32_t gCalls, gFailAt; // the call that fails, 0 for none
uint32_t gFailures;

// Logs the numbers the function is given, not the pointers.
template <uint32_t Code, auto Real, auto Failure> struct Logged;
template <uint32_t Code, class R, class... A, R(WINAPI *Real)(A...), auto Failure> struct Logged<Code, Real, Failure> {
    static R WINAPI Call(A... arguments)
    {
        Log({Code});
        const auto log = [](auto argument) {
            if constexpr (std::is_integral_v<decltype(argument)>) Log({uint32_t(argument)});
        };
        (log(arguments), ...);
        if (++gCalls == gFailAt) {
            ++gFailures;
            return R(Failure);
        }
        return Real(arguments...);
    }
};
struct ImportCell : Cell<void *> {
    template <class F> ImportCell(uint32_t rva, F *function) : Cell(rva) { *at = reinterpret_cast<void *>(function); }
};
struct Multimedia {
    ImportCell ascend{0xd9a624, &Logged<0x24, &::mmioAscend, 1>::Call}, descend{0xd9a628, &Logged<0x28, &::mmioDescend, 1>::Call};
    ImportCell advance{0xd9a62c, &Logged<0x2c, &::mmioAdvance, 1>::Call}, setInfo{0xd9a630, &Logged<0x30, &::mmioSetInfo, 1>::Call};
    ImportCell getInfo{0xd9a634, &Logged<0x34, &::mmioGetInfo, 1>::Call}, seek{0xd9a638, &Logged<0x38, &::mmioSeek, -1>::Call};
    ImportCell close{0xd9a640, &::mmioClose}, open{0xd9a644, &Logged<0x44, &::mmioOpenA, nullptr>::Call};
    ImportCell read{0xd9a650, &Logged<0x50, &::mmioRead, 0>::Call};
};

std::string SandboxFile(const char *name)
{
    std::string path;
    for (const wchar_t c : difftest::SandboxPath(std::wstring(name, name + std::strlen(name)))) path += char(c);
    return path;
}
void WriteBytes(const std::string &path, const Bytes &bytes)
{
    const HANDLE file = CreateFileA(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    DWORD written = 0;
    if (file == INVALID_HANDLE_VALUE || !WriteFile(file, bytes.data(), DWORD(bytes.size()), &written, nullptr))
        std::fprintf(stderr, "cannot write %s\n", path.c_str());
    CloseHandle(file);
}

// A .wav file with `size` samples' bytes; sometimes one that can't be used.
Bytes MakeWave(uint32_t size, bool good)
{
    Bytes chunks;
    if (Roll(3) == 0) { // a chunk nobody asks for
        Add(chunks, "fact", 4);
        AddWord(chunks, 4);
        AddWord(chunks, gRng());
    }
    static const uint32_t kFormatSizes[] = {16, 18, 40, 20};
    const uint32_t formatSize = good || Roll(12) ? kFormatSizes[Roll(4)] : 14;
    Add(chunks, good || Roll(12) ? "fmt " : "fmtx", 4);
    AddWord(chunks, formatSize);
    const uint16_t tag = good || Roll(12) ? 1 : 0x55;
    Add(chunks, &tag, 2);
    AddRandom(chunks, formatSize - 2);
    if (Roll(3) == 0) {
        Add(chunks, "LIST", 4);
        AddWord(chunks, 6);
        AddRandom(chunks, 6);
    }
    Add(chunks, good || Roll(12) ? "data" : "Data", 4);
    AddWord(chunks, size);
    AddRandom(chunks, size);

    Bytes bytes;
    Add(bytes, good || Roll(12) ? "RIFF" : "RIFX", 4);
    AddWord(bytes, uint32_t(chunks.size()) + 4);
    Add(bytes, good || Roll(12) ? "WAVE" : "WAVX", 4);
    Add(bytes, chunks.data(), chunks.size());
    return bytes;
}

void LogWave(void *source)
{
    uint32_t words[sizeof(cGZWave) / 4];
    std::memcpy(words, source, sizeof(words));
    Log({vtpair::IsTableOf(words[0], SideNow(), cGZWave::kVTable), uint32_t(words[9] != 0)}); // the file
    for (uint32_t i = 10; i < 25; ++i) Log({words[i]});                                       // chunks and format
    Log({words[25], words[26], uint32_t(words[27] != 0)});                                    // error, references, locked
}

// ---- files in memory ----

struct XaHandle {
    const Bytes *bytes;
    uint32_t position;
    bool isOpen;
};
Bytes gXaFiles[3];
std::vector<XaHandle> gOpenFiles;
XaHandle *FileOf(HANDLE handle)
{
    const uint32_t index = P(handle) - 0x100;
    return index < gOpenFiles.size() && gOpenFiles[index].isOpen ? &gOpenFiles[index] : nullptr;
}

HANDLE WINAPI OpenXaFile(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security, DWORD creation, DWORD flags, HANDLE other)
{
    Log({0x60, Hash(name), access, share, P(security), creation, flags, P(other)});
    if (++gCalls == gFailAt) return ++gFailures, nullptr;
    if (name[0] < '0' || name[0] > '2') return INVALID_HANDLE_VALUE;
    gOpenFiles.push_back({&gXaFiles[name[0] - '0'], 0, true});
    return reinterpret_cast<HANDLE>(uintptr_t(0x100 + gOpenFiles.size() - 1));
}
BOOL WINAPI ReadXaFile(HANDLE handle, LPVOID out, DWORD size, LPDWORD read, LPOVERLAPPED overlapped)
{
    Log({0x61, P(handle), size, P(overlapped)});
    XaHandle *const file = FileOf(handle);
    if (++gCalls == gFailAt) return ++gFailures, FALSE;
    if (!file) return FALSE;
    *read = std::min(size, DWORD(file->bytes->size()) - file->position);
    std::memcpy(out, file->bytes->data() + file->position, *read);
    if (size == 0x10) std::memset(static_cast<uint8_t *>(out) + *read, 0, size - *read); // the format
    file->position += *read;
    return TRUE;
}
DWORD WINAPI SeekXaFile(HANDLE handle, LONG distance, PLONG high, DWORD method)
{
    Log({0x62, P(handle), uint32_t(distance), P(high), method});
    XaHandle *const file = FileOf(handle);
    if (++gCalls == gFailAt) return ++gFailures, INVALID_SET_FILE_POINTER;
    if (!file) return INVALID_SET_FILE_POINTER;
    return file->position = std::min(uint32_t(distance), uint32_t(file->bytes->size()));
}
BOOL WINAPI CloseXaFile(HANDLE handle)
{
    XaHandle *const file = FileOf(handle);
    Log({0x63, P(handle), uint32_t(file != nullptr)});
    if (file) file->isOpen = false;
    return file != nullptr;
}
struct XaFiles {
    ImportCell open{0xd9a1ac, &OpenXaFile}, read{0xd9a20c, &ReadXaFile}, seek{0xd9a1b0, &SeekXaFile}, close{0xd9a17c, &CloseXaFile};
};

Bytes MakeXa()
{
    Bytes bytes;
    const uint32_t channels = Roll(12) == 0 ? Roll(4) : 1 + Roll(2);
    const uint32_t blockSize = channels == 2 ? 30 : 15;
    const uint32_t blocks = Roll(5) == 0 ? 250 + Roll(40) : Roll(12);
    const char magic[4] = {Roll(16) ? 'X' : 'x', Roll(16) ? 'A' : 'a', char(gRng()), char(gRng())};
    Add(bytes, magic, 4);
    const uint32_t samples = blocks * 56 * (channels == 2 ? 2 : 1);
    AddWord(bytes, Roll(4) == 0 ? samples + Roll(200) : samples - (samples ? Roll(50) : 0)); // more than there are, or fewer
    const uint16_t tags[2] = {uint16_t(Roll(16) ? 1 : Roll(4)), uint16_t(channels)};
    Add(bytes, tags, 4);
    AddRandom(bytes, 12);
    for (uint32_t i = 0; i < blocks * blockSize; ++i) {
        uint8_t byte = uint8_t(gRng());
        if (i % blockSize < blockSize / 15) byte = uint8_t((byte & 0x30) | (Roll(5) == 0 ? Roll(16) : 5 + Roll(8)));
        bytes.push_back(byte);
    }
    if (Roll(20) == 0) bytes.resize(Roll(0x19)); // cut off in the headers
    return bytes;
}

void LogXa(void *source)
{
    std::vector<uint32_t> words(sizeof(cWaveXA) / 4);
    std::memcpy(words.data(), source, sizeof(cWaveXA));
    Log({vtpair::IsTableOf(words[0], SideNow(), cWaveXA::kVTable), words[1]});
    gLog.insert(gLog.end(), words.begin() + 0x28 / 4, words.end());
}

} // namespace

DIFF_TEST(GZWave_Run, 0xb22391)
{
    // Also reached: 0xb2793b, 0xb279f5, 0xb27a31, 0xb27a72, 0xb27a7a, 0xb27cfe, 0xb28075, 0xb28088, 0xb28102, 0xb283e7, 0xb28570,
    // 0xb285f2, 0xb28620, 0xb28642, 0xb2864a.
    const GameHeap heap;
    const Multimedia library;
    const std::string kFiles[] = {SandboxFile("one.wav"), SandboxFile("two.wav"), SandboxFile("none.wav")};
    gFailures = 0;
    uint32_t bytesRead = 0, locked = 0, deleted = 0;
    CompareSides(ctx, 500, [&](uint32_t seed) {
        if (!gOurs) { // both sides read the same files
            WriteBytes(kFiles[0], MakeWave(Roll(4) ? Roll(300) : 8000 + Roll(20000), true));
            WriteBytes(kFiles[1], MakeWave(Roll(300), false));
        }
        gRng.seed(~seed);
        gCalls = 0;
        gFailAt = Roll(3) ? 0 : 1 + Roll(30);
        void *const source = Make(0xb22391, &cGZWave::Create);
        LogWave(source);
        if (Roll(4)) Log({CallSlot<uint32_t>(source, 1)}); // a source without references goes just the same
        SetName(source, kFiles[Roll(8) == 0 ? 2 : Roll(4) == 0].c_str());
        Bytes out(0x8000);
        for (uint32_t i = 0, operations = 3 + Roll(30); i < operations; ++i) {
            const uint32_t operation = Roll(18);
            Log({0xffff0000 | operation});
            const bool isLocked = CallSlot<bool>(source, 23), hasFailed = CallSlot<uint32_t>(source, 20) != 0;
            switch (operation) {
            case 0: case 1: case 2: Log({CallSlot<bool>(source, 6)}); break;
            case 3: case 4: case 5: case 6: case 7: {
                if (hasFailed) break;
                const uint32_t size = Roll(4) == 0 ? Roll(uint32_t(out.size())) : Roll(200);
                std::fill(out.begin(), out.end(), uint8_t(0x33));
                const uint32_t read = CallSlot<uint32_t>(source, 10, static_cast<void *>(out.data()), size);
                bytesRead += read;
                Log({read});
                LogBytes(out.data(), size + 1);
                break;
            }
            case 8: Log({CallSlot<bool>(source, 11)}); break;
            case 9: Log({CallSlot<bool>(source, 16, gRng())}); break;
            case 10: {
                if (isLocked || hasFailed || !CallSlot<bool>(source, 8)) break;
                uint32_t size = 0x5e5e;
                uint8_t *data = nullptr;
                Log({CallSlot<bool>(source, 21, &data, Roll(3) ? &size : nullptr), size});
                Log({uint32_t(data != nullptr)});
                (data ? locked : deleted) += 1;
                if (!data) static_cast<uint32_t *>(source)[27] = 0;
                break;
            }
            case 11: Log({CallSlot<bool>(source, 22)}); break;
            case 12: Log({CallSlot<bool>(source, 7)}); break;
            case 13: Log({CallSlot<bool>(source, 19)}); break;
            case 14: SetName(source, kFiles[Roll(3)].c_str()); break;
            case 15: LogName(source); break;
            case 16:
                CallSlot<void>(source, 3, nullptr);
                Log({CallSlot<bool>(source, 8), CallSlot<uint32_t>(source, 9), P(CallSlot<void *>(source, 12)) - P(source)});
                Log({CallSlot<bool>(source, 13), CallSlot<bool>(source, 14, false), CallSlot<uint32_t>(source, 15)});
                Log({CallSlot<uint32_t>(source, 20)});
                break;
            default:
                Log({CallSlot<uint32_t>(source, 1)});
                LogQueries(source, {1, 0x3afd825f, 0x3afd825e, 0});
                if (static_cast<uint32_t *>(source)[26] > 1) Log({CallSlot<uint32_t>(source, 2)});
                break;
            }
            LogWave(source);
        }
        if (Roll(2)) CallSlot<void>(source, 18);
        else Log({CallSlot<uint32_t>(source, 2)});
    });
    fuzz::RequireOccurred(ctx, "a library call failed", gFailures);
    fuzz::RequireOccurred(ctx, "a source without samples left was locked", locked);
    fuzz::RequireOccurred(ctx, "locked samples were deleted", deleted);
    fuzz::RequireOccurred(ctx, "samples were read", bytesRead);
}

// Finds 100 bytes more of samples than there are.
MMRESULT WINAPI DescendTooFar(HMMIO file, LPMMCKINFO chunk, const MMCKINFO *parent, UINT flags)
{
    const MMRESULT result = ::mmioDescend(file, chunk, parent, flags);
    if (chunk->ckid == mmioFOURCC('d', 'a', 't', 'a')) chunk->cksize += 100;
    return result;
}

// Ours only: a file that ends before its samples do.
DIFF_TEST(GZWave_Truncated, 0xb283e7)
{
    // Also: 0xb28088.
    const Multimedia library;
    const ImportCell descend(0xd9a628, &DescendTooFar);
    gOurs = true;
    gContext = &ctx;
    gFailAt = 0;
    gRng.seed(1);
    const std::string path = SandboxFile("short.wav");
    const Bytes file = MakeWave(900, true);
    WriteBytes(path, file);
    const cRZAutoRefCount<cGZWave> source(cGZWave::Create());
    source->SetFileName(path.c_str());
    Bytes out(1000, 0x33);
    const bool opened = source->Open();
    const uint32_t size = source->GetDataSize(), read = source->Read(out.data(), 1000);
    if (!opened || size != 1000 || read != 900 || std::memcmp(out.data(), file.data() + file.size() - 900, 900) != 0 || out[900] != 0x33)
        ctx.Fail("opened %d, %u bytes, %u read", opened, size, read);

    void *data = &out;
    uint32_t locked = 0;
    const bool rewound = source->Rewind(), answer = source->Lock(&data, &locked);
    if (!rewound || !answer || data || locked != 900 || source->IsLocked())
        ctx.Fail("rewound %d, Lock %d: %u bytes, locked %d", rewound, answer, locked, source->IsLocked());
    ctx.cases += 2;
}

DIFF_TEST(WaveXA_Run, 0xb223a7)
{
    // Also reached: 0xb2798d, 0xb27a13, 0xb27a50, 0xb27aae, 0xb27ad8, 0xb27ae4, 0xb27b56, 0xb27b5d, 0xb27b64, 0xb27d35, 0xb27d6c,
    // 0xb2806e, 0xb2807d, 0xb280d7, 0xb2826b, 0xb283b5, 0xb284b1, 0xb285b0, 0xb28609, 0xb28631, 0xb28664.
    const GameHeap heap;
    const XaFiles files;
    gFailures = 0;
    uint32_t bytesRead = 0;
    CompareSides(ctx, 2000, [&](uint32_t) {
        for (Bytes &file : gXaFiles) file = MakeXa();
        std::vector<XaHandle>().swap(gOpenFiles);
        gCalls = 0;
        gFailAt = Roll(3) ? 0 : 1 + Roll(12);
        void *const source = Make(0xb223a7, &cWaveXA::Create);
        LogXa(source);
        if (Roll(4)) Log({CallSlot<uint32_t>(source, 1)});
        static const char *const kNames[] = {"0", "1", "2", "none"};
        SetName(source, kNames[Roll(4)]);
        Bytes out(0x4000);
        for (uint32_t i = 0, operations = 3 + Roll(25); i < operations; ++i) {
            const uint32_t operation = Roll(18);
            Log({0xffff0000 | operation});
            switch (operation) {
            case 0: case 1: Log({CallSlot<bool>(source, 6)}); break;
            case 2: case 3: case 4: case 5: case 6: case 7: case 8: {
                const uint32_t size = Roll(5) == 0 ? Roll(uint32_t(out.size())) : Roll(6) == 0 ? 0x80000000u + Roll(9) : Roll(200);
                if (size > out.size() && static_cast<uint32_t *>(source)[0xf8c / 4] > out.size()) break;
                std::fill(out.begin(), out.end(), uint8_t(0x33));
                const uint32_t read = CallSlot<uint32_t>(source, 10, static_cast<void *>(out.data()), size);
                if (read < 0x80000000u) bytesRead += read;
                Log({read});
                LogBytes(out.data(), out.size());
                break;
            }
            case 9: Log({CallSlot<bool>(source, 11)}); break;
            case 10: {
                uint32_t size = 0x5e5e;
                uint8_t *data = nullptr;
                Log({CallSlot<bool>(source, 20, &data, Roll(3) ? &size : nullptr), size});
                if (size == 0x14) LogBytes(data, size);
                ::operator delete[](data);
                break;
            }
            case 11: { // nothing locks it, but it frees what it has
                Log({CallSlot<bool>(source, 22)});
                if (Roll(2)) static_cast<uint8_t **>(source)[0x28 / 4] = new uint8_t[5];
                Log({CallSlot<bool>(source, 22), CallSlot<bool>(source, 21), CallSlot<bool>(source, 22)});
                break;
            }
            case 12: Log({CallSlot<bool>(source, 7)}); break;
            case 13: case 14: SetName(source, kNames[Roll(4)]); break;
            case 15: LogName(source); break;
            case 16:
                CallSlot<void>(source, 3, nullptr);
                Log({CallSlot<bool>(source, 8), CallSlot<uint32_t>(source, 9), P(CallSlot<void *>(source, 12)) - P(source)});
                Log({CallSlot<bool>(source, 13), CallSlot<bool>(source, 14, false), CallSlot<uint32_t>(source, 15)});
                Log({CallSlot<bool>(source, 16, 0u), CallSlot<uint32_t>(source, 19)});
                break;
            default:
                Log({CallSlot<uint32_t>(source, 1)});
                LogQueries(source, {1, 0x3afd825f, 0x3afd825e, 0});
                if (static_cast<uint32_t *>(source)[1] > 1) Log({CallSlot<uint32_t>(source, 2)});
                break;
            }
            LogXa(source);
        }
        if (Roll(2)) CallSlot<void>(source, 18);
        else Log({CallSlot<uint32_t>(source, 2)});
        for (const XaHandle &file : gOpenFiles) Log({uint32_t(file.isOpen)});
        std::vector<XaHandle>().swap(gOpenFiles);
        for (Bytes &file : gXaFiles) Bytes().swap(file);
    });
    fuzz::RequireOccurred(ctx, "a file function failed", gFailures);
    fuzz::RequireOccurred(ctx, "samples were read", bytesRead);
}
