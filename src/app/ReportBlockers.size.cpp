#include "app/ReportBlockers.h"

#include "app/AppServices2.h"
#include "app/ReportText.h"
#include "game/import_slots.h"
#include "game/vtable.h"
#include "gz/GZCOM.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/RZTextConvert.h"
#include "rz/WinApiTables.h"

#define NOMINMAX
#include <windows.h>

#include <direct.h>

#include <cstring>
#include <list>
#include <new>
#include <string>

namespace appbase {
namespace {

constexpr IatSlot kIatGetModuleFileNameA = &ts2_rva_d9a16c, kIatVirtualQuery = &ts2_rva_d9a1cc;
// The wide directory functions (CreateDirectoryW at +0xc, RemoveDirectoryW at +0x10 of ts2_rva_10cb614, an owned static:
// rz/WinApiTables.h) are looked up at run time.

// The report and dump file names: directory, base name, date, time and extension.
constexpr char kNameFormat[] = "%s%s %04u.%02u.%02u %02u.%02u.%02u%s";
constexpr char kReportExtension[] = ".txt";
constexpr char kDumpExtension[] = ".mdmp";

} // namespace

// ---- 0x1bbe01 ----

uint32_t __cdecl FindModuleOfAddress(const void *address, cIGZString *name, uint32_t *section, uint32_t *offset)
{
    *section = 0;
    *offset = 0;
    MEMORY_BASIC_INFORMATION info; // 0x1c bytes, filled by the call
    if (!ImportSlot<SIZE_T(WINAPI *)(const void *, MEMORY_BASIC_INFORMATION *, SIZE_T), kIatVirtualQuery>()(address, &info, 0x1c)) return 0;
    const uint8_t *base = static_cast<const uint8_t *>(info.AllocationBase);
    char path[0x200];
    std::memset(path, 0, sizeof(path));
    if (!base) return 0;
    if (!ImportSlot<DWORD(WINAPI *)(const void *, char *, DWORD), kIatGetModuleFileNameA>()(base, path, 0x1ff)) return 0;
    path[0x1ff] = 0;
    {
        cRZString text(path);
        as2::ConvertStringFrom(text.AsInterface(), RZText::kSystemCodePage, name);
    }
    // The module read as a PE image: its section headers follow the optional header.
    const auto *dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(base);
    const auto *nt = reinterpret_cast<const IMAGE_NT_HEADERS32 *>(base + dos->e_lfanew);
    uint32_t count = nt->FileHeader.NumberOfSections;
    const IMAGE_SECTION_HEADER *sections = IMAGE_FIRST_SECTION(nt);
    uint32_t rva = static_cast<uint32_t>(static_cast<const uint8_t *>(address) - base);
    for (uint32_t index = 0; index < count; ++index, ++sections) {
        uint32_t virtualSize = sections->Misc.VirtualSize;
        uint32_t virtualAddress = sections->VirtualAddress;
        uint32_t rawSize = sections->SizeOfRawData;
        if (rva < virtualAddress) continue;
        uint32_t size = rawSize < virtualSize ? virtualSize : rawSize;
        if (rva <= virtualAddress + size) {
            *section = index + 1;
            *offset = rva - virtualAddress;
            return 1;
        }
    }
    return 0;
}

// ---- 0x1c4caf ----

uint32_t __cdecl CreateDirectories(cRZString *path)
{
    std::list<cRZString> created;
    cRZString whole(*path);
    cRZString current;
    std::string &text = whole.mString;
    uint32_t length = static_cast<uint32_t>(text.size());
    uint32_t at = 0;
    uint32_t result = 0;
    if (length != 0) {
        if (text[length - 1] != '\\' && text[length - 1] != '/') {
            text.push_back('\\');
            length = static_cast<uint32_t>(text.size());
        }
        // "\\server\": the first three backslashes are copied without being created.
        if (length >= 3 && text[0] == '\\' && text[1] == '\\' && text[2] != '\\') {
            uint32_t slashes = 0;
            while (at < length && slashes < 3) {
                if (text[at] == '\\') ++slashes;
                current.mString.push_back(text[at]);
                ++at;
            }
        }
        result = 1;
        using CreateW = BOOL(WINAPI *)(const wchar_t *, void *);
        using RemoveW = BOOL(WINAPI *)(const wchar_t *);
        for (; at < length; ++at) {
            char c = text[at];
            current.mString.push_back(c);
            if (c != '\\' && c != '/') continue;
            if (as2::DirectoryExists(&current)) continue;
            CreateW createW = reinterpret_cast<CreateW>(ts2_rva_10cb614.createDirectory);
            RemoveW removeW = reinterpret_cast<RemoveW>(ts2_rva_10cb614.removeDirectory);
            if (createW && removeW) {
                bool ok;
                {
                    std::u16string wide;
                    as2::StringToUtf16(&wide, current.AsInterface()); // raw storage in the original: same layout
                    ok = createW(reinterpret_cast<const wchar_t *>(wide.c_str()), nullptr) != 0;
                }
                if (!ok) {
                    // ORIGINAL-BUG: the directories made so far are removed in the order they were
                    // made, parents first, so every removal but the last fails on a non-empty
                    // directory and the partial tree stays.
                    for (const cRZString &made : created) {
                        std::u16string name;
                        as2::StringToUtf16(&name, made.AsInterface());
                        removeW(reinterpret_cast<const wchar_t *>(name.c_str()));
                    }
                    result = 0;
                    break;
                }
                created.push_back(current);
            } else {
                cRZString converted;
                RZText::ConvertStringToString(*current.AsInterface(), *converted.AsInterface(), -1);
                int status = _mkdir(converted.mString.c_str());
                if (status != 0) {
                    // ORIGINAL-BUG: same removal order as above (and here the unconverted text).
                    for (const cRZString &made : created) _rmdir(made.mString.c_str());
                    result = 0;
                    break;
                }
                created.push_back(current);
            }
        }
    }
    return result;
}

// ---- 0x1bd49b ----

void ExceptionReporterObject::NameFiles()
{
    cRZString directory(mDirectory);
    if (!as2::DirectoryExists(&directory)) {
        CreateDirectories(&directory);
        if (!as2::DirectoryExists(&directory)) {
            cRZString module;
            GetModulePath(module.AsInterface());
            GetModuleDirectory(module.AsInterface(), directory.AsInterface());
        }
    }
    const cRZDate today;
    const cRZTime now;
    uint32_t year = today.GetYear();
    uint32_t month = today.GetMonth();
    uint32_t day = today.GetDay();
    uint32_t hour = now.GetHour();
    uint32_t minute = now.GetMinute();
    uint32_t second = now.seconds % 60;
    const char *format = kNameFormat;
    const char *dir = directory.mString.c_str();
    mReportFile.Sprintf(format, dir, mReportName.mString.c_str(), year, month, day, hour, minute, second,
                        kReportExtension);
    mDumpFile.Sprintf(format, dir, mDumpName.mString.c_str(), year, month, day, hour, minute, second,
                      kDumpExtension);
}

// ---- the text file's line reading ----

void __cdecl AssignText(const std::string *text, cRZString *dst)
{
    reinterpret_cast<RZStringSlot *>(&dst->mString)->Assign(*text);
}

void __cdecl AssignNarrowed(const std::u16string *wide, cRZString *dst)
{
    dst->mString.resize(0);
    int32_t count = static_cast<int32_t>(wide->size());
    for (int32_t i = 0; i < count; ++i) {
        char16_t unit = (*wide)[i];
        dst->mString.push_back(unit > 0x7f ? '?' : static_cast<char>(unit));
    }
}

namespace {

constexpr uint32_t kCarriageReturn = 0xd, kLineFeed = 0xa;
constexpr int32_t kChunk = 0x80; // bytes read at a time

} // namespace

} // namespace appbase

bool cRZTextFile::ReadLine(cIGZString &out)
{
    using namespace appbase;
    bool result = false;
    bool wasOpen = IsOpen();
    out.Resize(0);
    if (!wasOpen && !Open(1, 2, 1)) return result;

    int32_t position = Position();
    int32_t length = static_cast<int32_t>(Length());
    if (length <= position) return result;

    int32_t remaining = length - position;
    int32_t charSize = mCharSize;
    int32_t step = (charSize == 2 ? 1 : 0) + 1;
    bool foundTerminator = false;
    // The original's buffer holds 0x80 bytes and the wide path reads up to twice what it filled; the
    // bytes past the 0x80 are whatever the stack holds there, zero here.
    alignas(4) uint8_t buffer[0x100] = {};

    if (charSize == 2) mWide.resize(0);
    else mLine.resize(0);
    mText.Resize(0);

    if (remaining != 0) {
        for (;;) {
            int32_t chunk = remaining > kChunk ? kChunk : remaining;
            if (!Read(buffer, chunk)) break;
            remaining -= chunk;
            int32_t index = 0;
            if (chunk > 0) {
                for (;;) {
                    uint32_t unit = charSize == 2 ? reinterpret_cast<const uint16_t *>(buffer)[index >> 1] : buffer[index];
                    if (unit == kCarriageReturn || unit == kLineFeed) {
                        foundTerminator = true;
                        SeekToPosition(position + index + step);
                        uint32_t next = 0; // the original leaves the other bytes of this local unset (only step are read and used)
                        if (Read(&next, step)) {
                            uint32_t following = charSize == 2 ? (next & 0xffff) : (next & 0xff);
                            bool terminator = following == kCarriageReturn || following == kLineFeed;
                            if (!terminator || following == unit) {
                                // Not a CR LF / LF CR pair: step back over the character just read.
                                SeekToRelativePosition((charSize != 2 ? 1 : 0) - 2);
                            }
                        }
                        break;
                    }
                    index += step;
                    if (index >= chunk) break;
                }
            }
            // ORIGINAL-BUG: the wide buffer takes `index` UTF-16 units, but index counts bytes (see the header).
            if (mCharSize == 2) mWide.append(reinterpret_cast<const char16_t *>(buffer), static_cast<size_t>(index));
            else mLine.append(reinterpret_cast<const char *>(buffer), static_cast<size_t>(index));
            result = true;
            if (foundTerminator) break;
            position = Position();
            if (remaining == 0) break;
        }
    }
    if (mCharSize == 2) AssignNarrowed(&mWide, &mText);
    else AssignText(&mLine, &mText);
    out.FromChar(mText.mString.c_str(), static_cast<uint32_t>(mText.mString.size()));
    return result;
}

bool cRZTextFile::ReadLine(char *buffer, uint32_t &length)
{
    cRZString line;
    bool ok = ReadLine(*line.AsInterface());
    if (ok) {
        uint32_t count = length;
        if (line.mString.size() < count) count = static_cast<uint32_t>(line.mString.size());
        length = count;
        std::memcpy(buffer, line.mString.c_str(), count);
    }
    return ok;
}

namespace appbase {

void __fastcall ReportBlockersAdapters::NameFiles(ExceptionReporterObject *self, void *)
{
    self->ExceptionReporterObject::NameFiles();
}

uint32_t __fastcall ReportBlockersAdapters::ReadLineToString(cRZTextFile *self, void *, cIGZString *out)
{
    return self->cRZTextFile::ReadLine(*out);
}

uint32_t __fastcall ReportBlockersAdapters::ReadLineToBuffer(cRZTextFile *self, void *, char *buffer, uint32_t *length)
{
    return self->cRZTextFile::ReadLine(buffer, *length);
}


uint32_t __cdecl ReadFileLine(const char *path, int32_t lineIndex, cRZString *out)
{
    out->mString.resize(0);
    int32_t wanted = lineIndex >= 0 ? lineIndex : 0;
    cRZTextFile file(path);
    uint32_t ok = 0;
    if (file.mOpen || file.Open(1, 2, 1)) {
        char buffer[0x800];
        int32_t read = -1;
        uint32_t size = 0;
        do {
            size = 0x800;
            if (!file.ReadLine(buffer, size)) break;
            ++read;
        } while (read < wanted);
        if (read == wanted) {
            out->mString.assign(buffer, size);
            ok = 1;
        }
        file.Close();
    }
    return ok;
}

} // namespace appbase
