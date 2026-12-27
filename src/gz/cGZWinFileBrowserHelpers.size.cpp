// cGZWinFileBrowser's records and the helpers its lists are filled with.
#include "gz/cGZWinFileBrowser.h"

#include "game/import_slots.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZFont.h"
#include "rz/MiscHelpersB.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZIniFile.h" // rzini::TrimTrailing
#include "ui/cIGZWinGrid.h"
#include "ui/cIGZWinTextEdit.h"

#include <cstring>
#include <memory>
#include <windows.h>

namespace winfilebrowser {

namespace {

constexpr uint32_t kEllipsisTextId = 0x5377be31; // the control manager's

bool IsSlash(char c) { return c == '\\' || c == '/'; }

cRZString GetEllipsis()
{
    auto *const controls = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB());
    if (auto *const text = controls ? static_cast<cIGZString *>(controls->GetUnidentified8C(kEllipsisTextId)) : nullptr)
        return cRZString(text->Data(), text->Strlen());
    return cRZString(ts2_rva_1062260);
}

DriveType DriveTypeOf(const char *root)
{
    switch (ImportSlot<UINT(WINAPI *)(const char *), &ts2_rva_d9a23c>()(root)) { // GetDriveTypeA
    case DRIVE_CDROM: return kCdDriveType;
    case DRIVE_FIXED: return kFixedDriveType;
    case DRIVE_REMOVABLE: return kRemovableDriveType;
    case DRIVE_RAMDISK: return kRamDriveType;
    case DRIVE_REMOTE: return kRemoteDriveType;
    default: return kUnknownDriveType;
    }
}

} // namespace

// ---- the records ----

// 0x962224
DriveEntry::DriveEntry() {}

// 0x9626b2, with the delete (DeletingDestructDrive below)
DriveEntry::~DriveEntry() {}

// 0x96223b
FileEntry::FileEntry() {}

// 0x962593
FileEntry::~FileEntry() {}

// 0x962264
Selection::Selection() {}

// 0x9625bf
Selection::~Selection() {}

// ---- texts and paths ----

// 0x965acf
void FitText(cRZString *text, int32_t width, cIGZFont *font)
{
    std::string &chars = text->mString;
    if (!font || chars.empty()) return;
    const uint32_t fitting = font->FitChars(chars.c_str(), chars.size(), width, nullptr);
    if (fitting == 0) {
        chars.clear();
        return;
    }
    if (fitting == chars.size()) return;

    const cRZString ellipsis = GetEllipsis();
    cGZRect extent = {};
    if (!ellipsis.mString.empty()) font->GetExtent(ellipsis.mString.c_str(), ellipsis.mString.size(), &extent);
    const int32_t ellipsisWidth = extent.right - extent.left;
    if (ellipsisWidth >= width) {
        chars.clear();
        return;
    }
    chars.erase(font->FitChars(chars.c_str(), chars.size(), width - ellipsisWidth, nullptr));
    rzini::TrimTrailing(*text);
    chars += ellipsis.mString;
}

// 0x1c3847
bool SplitPathParts(const char *path, char (*parts)[kPathPartSize], int32_t *count)
{
    constexpr int32_t kMaxPartLength = 0xfe; // with a slash and the end of the text it fits in a part
    const int32_t room = *count;
    int32_t found = 0;
    *count = 0;

    // Takes the characters from `first` on as the next part.
    const auto addPart = [&](const char *first, int32_t length) {
        // DEVIATION(ub-fix): 0x1c38fb copies the part, past the end of its room when it is long enough, and only then
        // looks at the length (0x1c390a).
        if (length < 1 || length > kMaxPartLength) return false;
        char *const part = parts[found++];
        std::memcpy(part, first, length);
        if (!IsSlash(part[length - 1])) part[length++] = '\\';
        part[length] = '\0';
        return true;
    };

    const int32_t length = int32_t(std::strlen(path));
    if (length == 0) return false;
    int32_t last = length - 1; // the last character that is not in a part yet
    for (int32_t at = IsSlash(path[last]) ? last - 1 : last; at >= 0 && found + 1 < room; --at) {
        if (IsSlash(path[at])) {
            if (!addPart(path + at + 1, last - at)) return false;
            last = at;
        } else if (at == 0) {
            // ORIGINAL-BUG: `last` is taken for the slash that ends the part; a path without any loses its last character,
            // here and below (0x1c38df, 0x1c3973).
            if (!addPart(path, last)) return false;
            last = 0;
        }
    }
    if (last > 0 && found < room && !addPart(path, last)) return false;
    *count = found;
    return true;
}

// 0x1c5736
bool ListDrives(std::list<cRZString> *names, std::list<uint32_t> *types)
{
    // GetLogicalDriveStringsA
    const auto getDriveStrings = ImportSlot<DWORD(WINAPI *)(DWORD, char *), &ts2_rva_d9a248>();
    names->clear();
    types->clear();
    const uint32_t size = getDriveStrings(0, nullptr); // with the zero that ends the list
    if (size == 0) return false;
    const std::unique_ptr<char[]> drives(new char[size + 2]);
    if (getDriveStrings(size + 1, drives.get()) == 0) return false;

    const char *const end = drives.get() + size - 1;
    for (char *drive = drives.get(); drive < end; drive += std::strlen(drive) + 1) {
        if (*drive < 'a') *drive += 'a' - 'A';
        names->emplace_back(drive);
        types->push_back(DriveTypeOf(drive));
    }
    return true;
}

} // namespace winfilebrowser

// ---- cGZWinFileBrowser ----------------------------------------------------------------------------------------------

// 0x966094
int32_t cGZWinFileBrowser::FindFileRow(const cRZString *name)
{
    constexpr int32_t kMostRows = 0x400; // looked at when the grid does not know its last one

    const winfilebrowser::ColumnPlace &names = mColumns[kNameColumn];
    if (!mFileGrid || !names.mVisible) return 0;
    cGZRect cells;
    mFileGrid->GetCellBounds(&cells);
    int32_t rows = cells.bottom + 1;
    if (rows == 0 || rows == -1) rows = kMostRows;
    cRZString text;
    for (int32_t row = 0; row < rows; ++row) {
        if (mFileGrid->GetCellText(names.mColumn, row, &text) && text.mString == name->mString) return row;
    }
    return 0;
}

// 0x969316
void cGZWinFileBrowser::ApplyTypedFilter()
{
    mTypedFilter.mString = mNameEdit->GetInitialValue();
    if (!rzstring::EndsWith(mTypedFilter, "*", 1, true)) mTypedFilter.mString += '*';
    mUsesFilterGroup = false;
    mFilesDirty = true;
    Invalidate();
}

// ---- the hooks' entry points ----

winfilebrowser::DriveEntry *__fastcall cGZWinFileBrowserAdapters::ConstructDrive(void *memory)
{
    return ::new (memory) winfilebrowser::DriveEntry;
}

winfilebrowser::DriveEntry *__fastcall cGZWinFileBrowserAdapters::DeletingDestructDrive(winfilebrowser::DriveEntry *self, void *,
                                                                                         uint32_t flags)
{
    self->DriveEntry::~DriveEntry();
    if (flags & 1) ::operator delete(self, sizeof *self);
    return self;
}

winfilebrowser::FileEntry *__fastcall cGZWinFileBrowserAdapters::ConstructFile(void *memory)
{
    return ::new (memory) winfilebrowser::FileEntry;
}

void __fastcall cGZWinFileBrowserAdapters::DestructFile(winfilebrowser::FileEntry *self) { self->FileEntry::~FileEntry(); }

winfilebrowser::Selection *__fastcall cGZWinFileBrowserAdapters::ConstructSelection(void *memory)
{
    return ::new (memory) winfilebrowser::Selection;
}

void __fastcall cGZWinFileBrowserAdapters::DestructSelection(winfilebrowser::Selection *self) { self->Selection::~Selection(); }
