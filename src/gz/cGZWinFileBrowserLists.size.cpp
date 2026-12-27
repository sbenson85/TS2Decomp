// The directory cGZWinFileBrowser shows, the filters, its two lists and what is chosen in them.
#include "gz/cGZWinFileBrowser.h"

#include "app/AppServices2.h" // DirectoryExists
#include "app/ReportBlockers.h" // CreateDirectories
#include "app/SplitPath.h"
#include "gz/cIGZWinBtn.h"
#include "ifaces/cIGZWin.h"
#include "rz/DirectoryScan.h"
#include "rz/PathFileOps.h"
#include "rz/RZWildcard.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZFileName.h"
#include "ui/cIGZWinCombo.h"
#include "ui/cIGZWinTextEdit.h"

#include <algorithm>
#include <iterator>
#include <memory>

using winfilebrowser::DriveEntry;
using winfilebrowser::FileEntry;
using winfilebrowser::FilterEntry;
using winfilebrowser::FilterGroup;
using winfilebrowser::kPathPartSize;
using winfilebrowser::Selection;
using winfilebrowser::SelectionInfo;

namespace {

constexpr uint32_t kWholeText = 0xffffffff; // SetCellText's length of a text up to its end
constexpr uint32_t kCopied = 1;             // SetCellText and SetCellImage: the cell keeps its own copy, or counts the image

bool IsSlash(char c) { return c == '\\' || c == '/'; }

bool EndsWithSlash(const std::string &path) { return !path.empty() && IsSlash(path.back()); }

bool SameWithoutCase(const std::string &a, const std::string &b)
{
    cRZString first(a), second(b);
    rzstring::LowerCase(first);
    rzstring::LowerCase(second);
    return first.mString == second.mString;
}

// The folder that a directory is in, whole; false when it is in none.
bool GetParentDirectory(const cRZString &directory, cRZString *parent)
{
    char parts[2][kPathPartSize]; // the directory's own name, and all that is before it
    int32_t count = int32_t(std::size(parts));
    winfilebrowser::SplitPathParts(directory.mString.c_str(), parts, &count);
    if (count <= 1) return false;
    parent->mString = parts[1];
    return true;
}

FileEntry *MakeFileEntry(uint32_t type, const cRZString &name)
{
    auto *const entry = new FileEntry;
    entry->mType = type;
    entry->mName.mString = name.mString;
    return entry;
}

void DeleteFilter(FilterEntry *filter)
{
    if (filter->mIcon) filter->mIcon->Release();
    delete filter;
}

} // namespace

// ---- the order of the files ----

// 0x9658d0
bool __cdecl winfilebrowser::CompareFiles(const FileEntry *a, const FileEntry *b, uint32_t files, uint32_t second,
                                          uint32_t folders)
{
    if (a->mType == FileEntry::kUpFolder) return true;
    if (b->mType == FileEntry::kUpFolder) return false;
    const uint32_t rankA = a->mType & 0xf;
    const uint32_t rankB = b->mType & 0xf;
    if (rankA != rankB) return folders == kFoldersFirst || folders == kFoldersFirstDown ? rankA < rankB : rankB < rankA;

    cRZString nameA(a->mName.mString), nameB(b->mName.mString), extensionA, extensionB;
    rzstring::LowerCase(nameA);
    rzstring::LowerCase(nameB);
    ExtensionOf(&nameA, &extensionA);
    ExtensionOf(&nameB, &extensionB);

    if (a->mType == FileEntry::kFolder) {
        const bool down = folders != kFoldersFirst && folders != kFoldersLast;
        return down ? nameB.mString < nameA.mString : nameA.mString < nameB.mString;
    }
    if (a->mType != FileEntry::kFile && a->mType != FileEntry::kOtherFile) return false;

    const bool sameName = nameA.mString == nameB.mString && (files == kByName || files == kByNameDown);
    const bool sameExtension = extensionA.mString == extensionB.mString && (files == kByExtension || files == kByExtensionDown);
    switch (sameName || sameExtension ? second : files) {
    case kByName: return nameA.mString < nameB.mString;
    case kByNameDown: return nameB.mString < nameA.mString;
    case kByExtension: return extensionA.mString < extensionB.mString;
    case kByExtensionDown: return extensionB.mString < extensionA.mString;
    default: return false;
    }
}

// ---- directories ----

// 0x965d55, slot 16's body too
bool cGZWinFileBrowser::GetDefaultPath(cIGZString *path)
{
    path->FromChar(mDirectory.Data(), mDirectory.Strlen());
    return true;
}

bool cGZWinFileBrowser::GetDirectory(cIGZString *path) { return cGZWinFileBrowser::GetDefaultPath(path); }

// 0x967a0d
bool cGZWinFileBrowser::SetDefaultPath(const cIGZString *path)
{
    cRZString directory(*path);
    const bool exists = as2::DirectoryExists(&directory);
    mDirectory.mString = exists ? directory.mString : mDefaultDirectory.mString;
    return exists;
}

// 0x96790f
bool cGZWinFileBrowser::SetDirectory(const cIGZString *path)
{
    SetDefaultPath(path);
    RefillFiles();
    return true;
}

// 0x9662d8
bool cGZWinFileBrowser::GoUp()
{
    cRZString parent;
    if (!GetParentDirectory(mDirectory, &parent)) return false;
    ChangeDirectory(&parent);
    return true;
}

// 0x9636f7
bool cGZWinFileBrowser::ChangeDirectory(const cIGZString *path)
{
    cRZString directory(*path);
    if (!as2::DirectoryExists(&directory)) return false;
    mDirectory.mString = directory.mString;
    Refresh();
    return true;
}

// 0x968104
bool cGZWinFileBrowser::SetNewFolderName(const cIGZString *name)
{
    mNewFolderName = *name;
    return true;
}

// 0x96508c: "New Folder", else "New Folder (2)" and so on.
bool cGZWinFileBrowser::CreateNewFolder()
{
    constexpr int32_t kLastNumber = 0x100;

    cRZString name(mNewFolderName.mString);
    cRZString path(mDirectory.mString + name.mString + '\\');
    for (int32_t number = 2; as2::DirectoryExists(&path) && number <= kLastNumber; ++number) {
        // DEVIATION(ub-fix): 0x965139 has the folder's name in the format itself, where a '%' of it would be read as one.
        name.Sprintf("%s (%d)", mNewFolderName.Data(), number);
        path.mString = mDirectory.mString + name.mString + '\\';
    }
    if (!uint8_t(appbase::CreateDirectories(&path))) return false;

    FillDrivePath();
    FillFiles();
    if (mFileGrid) {
        const int32_t row = FindFileRow(&name);
        mFileGrid->SetTopRow(row);
        if (!mFileGrid->IsCellVisible(0, row)) mFileGrid->SetFirstVisibleCell(0, row);
    }
    return true;
}

// 0x96522f: only one below the current directory, with all that is in it.
bool cGZWinFileBrowser::RemoveFolder(const cIGZString *path)
{
    const cRZString folder(*path);
    const std::string &directory = mDirectory.mString;
    if (!folder.mString.starts_with(directory) || folder.mString.size() == directory.size()) return false;
    if (!RemoveDirectoryPath(&folder, true)) return false;
    Refresh();
    return true;
}

// 0x966dfc: the first hard drive.
void cGZWinFileBrowser::ChooseDefaultDirectory()
{
    for (const DriveEntry *drive : mDrives) {
        if (drive->mKind != winfilebrowser::kHardDrive || drive->mName.mString.size() < 2) continue;
        mDefaultDirectory.mString = drive->mName.mString.substr(0, 2) + '\\';
        return;
    }
    mDefaultDirectory.mString = "c:\\";
}

// ---- filters ----

FilterGroup *cGZWinFileBrowser::FindFilterGroup(uint32_t group)
{
    if (group == kCurrentGroup) group = mFilterGroup;
    return group < mFilterGroups.size() ? &mFilterGroups[group] : nullptr;
}

uint32_t cGZWinFileBrowser::MakeFilterGroup(uint32_t group)
{
    if (group == kCurrentGroup) group = mFilterGroup;
    if (group >= mFilterGroups.size()) mFilterGroups.resize(group + 1);
    if (group >= mFilterGroupNames.size()) mFilterGroupNames.resize(group + 1);
    return group;
}

// 0x965f46
uint32_t cGZWinFileBrowser::GetFilterCount(uint32_t group)
{
    const FilterGroup *const filters = FindFilterGroup(group);
    return filters ? uint32_t(filters->size()) : 0;
}

// 0x965ed0
bool cGZWinFileBrowser::GetFilter(uint32_t index, cIGZString *pattern, cIGZBuffer **icon, uint32_t *number, uint32_t group)
{
    const FilterGroup *const filters = FindFilterGroup(group);
    if (!filters || index >= filters->size()) return false;
    const FilterEntry &filter = *(*filters)[index];
    pattern->FromChar(filter.mPattern.Data());
    *icon = filter.mIcon;
    *number = filter.mNumber;
    return true;
}

// 0x9635a5
bool cGZWinFileBrowser::AddFilter(const cIGZString *pattern, cIGZBuffer *icon, uint32_t number, uint32_t group)
{
    FilterGroup &filters = mFilterGroups[MakeFilterGroup(group)];
    auto *const filter = new FilterEntry;
    filter->mPattern = *pattern;
    filter->mIcon = icon;
    filter->mNumber = number;
    if (icon) icon->AddRef();
    filters.push_back(filter);
    RefillFiles();
    return true;
}

// 0x963671
bool cGZWinFileBrowser::SetFilterGroupName(const cIGZString *name, uint32_t group)
{
    group = MakeFilterGroup(group);
    mFilterGroupNames[group] = *name;
    if (mFilterCombo) mFilterCombo->AddElement(name, int32_t(group), 0);
    return true;
}

// 0x967473
bool cGZWinFileBrowser::RemoveFilter(const cIGZString *pattern, uint32_t group)
{
    FilterGroup *const filters = FindFilterGroup(group);
    if (!filters) return false;
    const auto found = std::find_if(filters->begin(), filters->end(), [pattern](const FilterEntry *filter) {
        return pattern->IsEqual(&filter->mPattern, true);
    });
    if (found == filters->end()) return false;
    DeleteFilter(*found);
    filters->erase(found);
    RefillFiles();
    return true;
}

// 0x967511
bool cGZWinFileBrowser::RemoveFilterByNumber(uint32_t number, uint32_t group)
{
    FilterGroup *const filters = FindFilterGroup(group);
    if (!filters) return false;
    const auto found = std::find_if(filters->begin(), filters->end(),
                                    [number](const FilterEntry *filter) { return filter->mNumber == number; });
    if (found == filters->end()) return false;
    DeleteFilter(*found);
    filters->erase(found);
    RefillFiles();
    return true;
}

// 0x96759e
bool cGZWinFileBrowser::RemoveFilters(uint32_t first, uint32_t count, uint32_t group)
{
    FilterGroup *const filters = FindFilterGroup(group);
    if (!filters || first >= filters->size()) return true;
    const auto begin = filters->begin() + first;
    const auto end = begin + std::min<size_t>(count, filters->size() - first);
    if (begin == end) return true;
    std::for_each(begin, end, DeleteFilter);
    filters->erase(begin, end);
    RefillFiles();
    return true;
}

// 0x96746b
bool cGZWinFileBrowser::RemoveAllFilters() { return ClearFilters(); }

// 0x9637cf: the names stay.
bool cGZWinFileBrowser::ClearFilters()
{
    for (FilterGroup &filters : mFilterGroups) {
        std::for_each(filters.begin(), filters.end(), DeleteFilter);
        filters.clear();
    }
    mFilterGroups.clear();
    mFilterGroup = 0;
    return true;
}

// 0x967933
bool cGZWinFileBrowser::SetFilterGroup(uint32_t group)
{
    if (group >= mFilterGroups.size()) return false;
    mUsesFilterGroup = true;
    mFilterGroup = group;
    if (mFilterCombo) mFilterCombo->SetInitialSelection(int32_t(group), false);
    // DEVIATION(ub-fix): 0x9679c9 does not look whether there is a name line (slot 11 can take it away).
    if (mTypesFilter && mNameEdit) {
        cRZString patterns;
        for (const FilterEntry *filter : mFilterGroups[group]) patterns.mString += filter->mPattern.mString;
        mNameEdit->SetText(&patterns, false);
    }
    RefillFiles();
    return true;
}

// ---- what is chosen ----

// 0x96624c
bool cGZWinFileBrowser::GetListSelection(SelectionInfo *selection)
{
    *selection = {mSelection.mKind, mSelection.mNumber, &mSelection.mPath, &mSelection.mDirectory, &mSelection.mName};
    return true;
}

// 0x966157: what the name line says counts more than the list.
bool cGZWinFileBrowser::GetSelection(SelectionInfo *selection)
{
    cGZWinFileBrowser::GetListSelection(selection);
    if (!mNameEdit) return true;
    cRZString typed;
    mNameEdit->GetText(typed);
    if (mSelection.mKind != Selection::kFile && typed.mString.empty()) return true;
    mSelection.mName.mString = typed.mString;
    mSelection.mPath.mString = mSelection.mDirectory.mString + mSelection.mName.mString;
    selection->mKind = Selection::kFile;
    return true;
}

// 0x96818c
bool cGZWinFileBrowser::SetSelectedFile(const cIGZString *path)
{
    char drive[0x100], folders[0x100], name[0x100], extension[0x100];
    appbase::SplitPath(path->Data(), drive, folders, name, extension);
    cRZString directory(drive);
    directory.mString += folders;
    if (!as2::DirectoryExists(&directory)) return false;

    mSelection.mDirectory.mString = directory.mString;
    mSelection.mName.mString = name;
    mSelection.mName.mString += extension;
    mSelection.mPath.mString = mSelection.mDirectory.mString + mSelection.mName.mString;
    mSelection.mKind = Selection::kFile;
    mDirectory.mString = directory.mString;
    RefillFiles();
    return true;
}

// 0x965d83: the extension is not given back.
bool cGZWinFileBrowser::GetDefaultSelection(uint32_t *kind, cIGZString *name, cIGZString *)
{
    *kind = mDefaultSelectionKind;
    *name = mDefaultSelectionName;
    return true;
}

// 0x967a7f
bool cGZWinFileBrowser::SetDefaultSelection(uint32_t kind, const cIGZString *name, const cIGZString *extension)
{
    mDefaultSelectionKind = kind;
    mDefaultSelectionName = *name;
    mDefaultSelectionName.mString += cRZString(*extension).mString;
    RefillFiles();
    return true;
}

bool cGZWinFileBrowser::ChooseFile(const FileEntry *file)
{
    if (!file) return false;
    cRZString name(file->mName.mString);
    switch (file->mType) {
    case FileEntry::kFile:
    case FileEntry::kOtherFile:
        mSelection.mKind = Selection::kFile;
        mSelection.mNumber = file->mNumber;
        break;
    case FileEntry::kFolder:
    case FileEntry::kUpFolder:
        mSelection.mKind = file->mType == FileEntry::kFolder ? Selection::kFolder : Selection::kUpFolder;
        mSelection.mNumber = 0;
        if (!EndsWithSlash(name.mString)) name.mString += '\\';
        break;
    default: return false;
    }
    mSelection.mDirectory.mString = mDirectory.mString;
    mSelection.mName.mString = name.mString;
    mSelection.mPath.mString = mDirectory.mString + name.mString;
    return true;
}

// 0x96649f
bool cGZWinFileBrowser::SelectFileRow(int32_t row)
{
    // DEVIATION(ub-fix): 0x9664b2 reads past the list for a row that is not in it, here and in slot 124 (0x966715).
    if (uint32_t(row) >= mFiles.size() || !ChooseFile(mFiles[row])) return false;
    if (mSelection.mKind == Selection::kFile && mNameEdit && !mTypesFilter)
        mNameEdit->SetTextRaw(mSelection.mName.Data(), mSelection.mName.Strlen(), false);
    mFileRow = row;
    NotifySelection(kNotifySelected);
    return true;
}

// 0x966702
bool cGZWinFileBrowser::OpenFileRow(int32_t row)
{
    if (uint32_t(row) >= mFiles.size() || !ChooseFile(mFiles[row])) return false;
    NotifySelection(kNotifyOpened);
    return true;
}

// 0x96640c
bool cGZWinFileBrowser::OpenFolderRow(uint32_t row)
{
    if (row >= mFiles.size()) return false;
    const FileEntry &file = *mFiles[row];
    if (file.mType == FileEntry::kUpFolder) {
        GoUp();
    } else if (file.mType == FileEntry::kFolder) {
        const cRZString directory(mDirectory.mString + file.mName.mString + '\\');
        ChangeDirectory(&directory);
    }
    return true;
}

// 0x966352: a drive, or one of the folders below it: the path is all rows up to it.
bool cGZWinFileBrowser::SelectDriveRow(int32_t row)
{
    if (row == mDriveRow) return true;
    int32_t at = 0;
    for (const DriveEntry *drive : mDrives) {
        if (at++ > row) break;
        if (drive->mDepth == 0) mDirectory.mString.clear();
        mDirectory.mString += drive->mName.mString + '\\';
    }
    Refresh();
    return true;
}

// ---- filling the lists ----

// 0x969376
bool cGZWinFileBrowser::Refresh()
{
    if (!as2::DirectoryExists(&mDirectory)) mDirectory.mString = mDefaultDirectory.mString;
    NotifyParent(kNotifyRefresh, &mDirectory);
    FillDrivePath();
    FillFiles();
    return true;
}

// 0x96606d
bool cGZWinFileBrowser::GetUpFolderText(cIGZString *text)
{
    *text = mUpFolderText;
    return true;
}

// 0x968141
bool cGZWinFileBrowser::SetUpFolderText(const cIGZString *text)
{
    mUpFolderText = *text;
    RefillFiles();
    return true;
}

// 0x966c8a
bool cGZWinFileBrowser::FillDrives()
{
    std::list<cRZString> names;
    std::list<uint32_t> types;
    winfilebrowser::ListDrives(&names, &types);
    auto type = types.begin();
    for (const cRZString &name : names) {
        uint32_t kind = winfilebrowser::kOtherDrive;
        uint32_t icon = winfilebrowser::kHardDriveIcon;
        switch (*type++) {
        case winfilebrowser::kFixedDriveType:
            kind = winfilebrowser::kHardDrive;
            break;
        case winfilebrowser::kRemovableDriveType:
            kind = winfilebrowser::kRemovableDrive;
            icon = winfilebrowser::kRemovableDriveIcon;
            break;
        case winfilebrowser::kCdDriveType:
            kind = winfilebrowser::kCdDrive;
            icon = winfilebrowser::kCdDriveIcon;
            break;
        case winfilebrowser::kRemoteDriveType:
            kind = winfilebrowser::kNetworkDrive;
            icon = winfilebrowser::kNetworkDriveIcon;
            break;
        }
        // DEVIATION(leak-fix): 0x966d78 drops the entry it made for a name that is too short.
        if (name.mString.size() < 2) continue;
        auto *const drive = new DriveEntry;
        drive->mName.mString = name.mString.substr(0, 2);
        drive->mKind = kind;
        drive->mIcon = mIcons[icon];
        mDrives.push_back(drive);
    }
    return true;
}

// 0x96860e: the folders of the current directory go below its drive, and the last of them is shown as the current one.
bool cGZWinFileBrowser::FillDrivePath()
{
    constexpr int32_t kMostParts = 0x30;

    std::erase_if(mDrives, [](DriveEntry *drive) {
        if (drive->mDepth == 0) return false;
        delete drive;
        return true;
    });

    mDriveRow = 0;
    mDriveColumnCount = 2;
    const std::string letter = mDirectory.mString.substr(0, 1);
    auto at = mDrives.begin();
    for (; at != mDrives.end() && !SameWithoutCase((*at)->mName.mString.substr(0, 1), letter); ++at) ++mDriveRow;
    if (at == mDrives.end()) return true;
    const DriveEntry *shown = *at++;

    const std::unique_ptr<char[][kPathPartSize]> parts(new char[kMostParts][kPathPartSize]);
    int32_t count = kMostParts;
    winfilebrowser::SplitPathParts(mDirectory.mString.c_str(), parts.get(), &count);
    for (int32_t part = count - 2; part >= 0; --part) { // the last one is the drive
        auto *const folder = new DriveEntry;
        folder->mName.mString = parts[part];
        if (EndsWithSlash(folder->mName.mString)) folder->mName.mString.pop_back();
        folder->mKind = winfilebrowser::kPathFolder;
        folder->mIcon = mIcons[winfilebrowser::kFolderIcon];
        folder->mDepth = count - 1 - part;
        mDrives.insert(at, folder);
        ++mDriveColumnCount;
        ++mDriveRow;
        shown = folder;
    }
    ShowDrive(*shown);
    return true;
}

void cGZWinFileBrowser::ShowDrive(const DriveEntry &drive)
{
    mDriveGrid->ClearSelection();
    if (drive.mIcon) mDriveGrid->SetCellImage(0, 0, As<cIGZLegacyImage>(drive.mIcon), kCopied);
    mDriveGrid->SetCellStyle(0, 0, &mIconStyle);
    if (drive.mIcon) mDriveGrid->SetColumnWidth(0, 1, int32_t(drive.mIcon->GetWidth()) + 2);
    cRZString name(drive.mName.mString);
    const int32_t width = mDriveGrid->GetWindow()->GetWidth() - mColumns[kIconColumn].mWidth - 3;
    winfilebrowser::FitText(&name, width, FontOf(mDriveStyle));
    mDriveGrid->SetCellText(1, 0, name.Data(), name.Strlen(), kCopied, false);
    mDriveGrid->SetCellStyle(1, 0, &mDriveStyle);
}

// 0x968959
bool cGZWinFileBrowser::FillFiles()
{
    DirectoryScan scan(&mDirectory, true, false, false);
    mFileGrid->ClearSelection();
    mFileGrid->ClearAllCells();
    ClearFiles();
    if (HasFlags(kListsFolders)) ListFolders(scan);
    if (HasFlags(kListsFiles)) ListFiles(scan);
    std::sort(mFiles.begin(), mFiles.end(), mOrder);

    SizeFileColumns();
    const auto count = int32_t(mFiles.size());
    int32_t chosen = -1;
    for (int32_t row = 0; row < count; ++row) {
        FillFileRow(row, *mFiles[row]);
        if (chosen < 0 && IsDefaultSelection(*mFiles[row])) chosen = row;
    }
    chosen = std::max(chosen, 0);

    mFileGrid->SetRowHeight(0, count, mRowHeight);
    mFileGrid->SetTopRow(0);
    mFileGrid->SetCellSelected(0, chosen, true);
    mFileGrid->LayOutNow();
    if (!mFileGrid->IsCellVisible(0, chosen)) mFileGrid->SetFirstVisibleCell(0, chosen);
    if (!mFiles.empty()) SelectFileRow(chosen);
    return true;
}

void cGZWinFileBrowser::ListFolders(DirectoryScan &scan)
{
    const cRZString everything(ts2_rva_1062258);
    scan.SetPattern(&everything, true);
    dscan::PathList folders;
    scan.ListFolders(&folders, 0);
    folders.sort([](const dscan::Path &a, const dscan::Path &b) { return a.s.mString < b.s.mString; });

    cRZString parent;
    const bool hasParent = GetParentDirectory(mDirectory, &parent);
    if (hasParent && HasFlags(kListsUpFolder)) mFiles.push_back(MakeFileEntry(FileEntry::kUpFolder, mUpFolderText));
    if (mUpFolderButton) mUpFolderButton->GetWindow()->SetFlag(kFlagEnabled, hasParent);
    for (const dscan::Path &folder : folders) mFiles.push_back(MakeFileEntry(FileEntry::kFolder, folder.s));
}

void cGZWinFileBrowser::ListFiles(DirectoryScan &scan)
{
    const cRZString everything(ts2_rva_1062258);
    scan.SetPattern(&everything, false);
    dscan::PathList files;
    scan.ListFiles(&files);
    for (const dscan::Path &file : files) {
        if (!IsListed(file.s)) continue;
        cRZString name;
        cRZFileName(file.s).GetFileName(&name);
        mFiles.push_back(MakeFileEntry(FileEntry::kFile, name));
    }
}

// Whether the filter lets a file through.
bool cGZWinFileBrowser::IsListed(const cRZString &path)
{
    if (mTypesFilter && !mUsesFilterGroup)
        return mTypedFilter.mString.empty() || RZWildcard::MatchCaseString(&path, &mTypedFilter, mCaseSensitiveFilter);
    if (mFilterGroups.empty() || mFilterGroups[mFilterGroup].empty()) return true;
    return std::ranges::any_of(mFilterGroups[mFilterGroup], [&](const FilterEntry *filter) {
        return RZWildcard::MatchCaseString(&path, &filter->mPattern, mCaseSensitiveFilter);
    });
}

// The names get what the other columns leave.
void cGZWinFileBrowser::SizeFileColumns()
{
    int32_t &nameWidth = mColumns[kNameColumn].mWidth;
    nameWidth = mFileGrid->GetWindow()->GetWidth() - 2;
    const uint32_t visibleRows = uint32_t(mFileGrid->GetWindow()->GetHeight()) / uint32_t(mRowHeight);
    if (mFiles.size() > visibleRows) nameWidth -= mScrollbarWidth;
    for (const Column column : {kIconColumn, kGapColumn, kExtensionColumn})
        if (mColumns[column].mVisible) nameWidth -= mColumns[column].mWidth;
    for (const Column column : {kIconColumn, kGapColumn, kNameColumn, kExtensionColumn})
        if (mColumns[column].mVisible) mFileGrid->SetColumnWidth(mColumns[column].mColumn, 1, mColumns[column].mWidth);
}

void cGZWinFileBrowser::FillFileRow(int32_t row, const FileEntry &file)
{
    const bool isFile = file.mType != FileEntry::kUpFolder && file.mType != FileEntry::kFolder;
    const winfilebrowser::ColumnPlace &icons = mColumns[kIconColumn];
    const winfilebrowser::ColumnPlace &names = mColumns[kNameColumn];
    const winfilebrowser::ColumnPlace &extensions = mColumns[kExtensionColumn];

    mFileGrid->SetCellStyle(mColumns[kGapColumn].mColumn, row, &mIconStyle);
    if (icons.mVisible) {
        cIGZBuffer *icon = mIcons[winfilebrowser::kFolderIcon];
        if (isFile) icon = file.mIcon ? file.mIcon : mIcons[winfilebrowser::kFileIcon];
        if (file.mType == FileEntry::kUpFolder) icon = mIcons[winfilebrowser::kUpFolderIcon];
        if (icon) mFileGrid->SetCellImage(icons.mColumn, row, As<cIGZLegacyImage>(icon), kCopied);
        mFileGrid->SetCellStyle(icons.mColumn, row, &mIconStyle);
    }
    if (extensions.mVisible) {
        if (isFile) {
            cRZString extension;
            ExtensionOf(&file.mName, &extension);
            if (extension.mString.size() > 1 && extension.mString.front() == '.') extension.mString.erase(0, 1);
            rzstring::LowerCase(extension);
            winfilebrowser::FitText(&extension, extensions.mWidth - 2, FontOf(mExtensionStyle));
            mFileGrid->SetCellText(extensions.mColumn, row, extension.Data(), kWholeText, kCopied, false);
        }
        mFileGrid->SetCellStyle(extensions.mColumn, row, &mExtensionStyle);
    }
    cRZString name(file.mName.mString);
    winfilebrowser::FitText(&name, names.mWidth - 2, FontOf(mNameStyle));
    mFileGrid->SetCellText(names.mColumn, row, name.Data(), kWholeText, kCopied, false);
    mFileGrid->SetCellStyle(names.mColumn, row, &mNameStyle);
}

// Whether slot 30 asked for it.
bool cGZWinFileBrowser::IsDefaultSelection(const FileEntry &file)
{
    if (file.mType == FileEntry::kUpFolder) return false;
    const uint32_t kind = file.mType == FileEntry::kFolder ? Selection::kFolder : Selection::kFile;
    if (kind != mDefaultSelectionKind) return false;
    return mDefaultSelectionName.mString.empty() || SameWithoutCase(file.mName.mString, mDefaultSelectionName.mString);
}

// 0x963780
bool cGZWinFileBrowser::ClearFiles()
{
    for (FileEntry *file : mFiles) delete file;
    mFiles.clear();
    return true;
}

// 0x963750
bool cGZWinFileBrowser::ClearDrives()
{
    for (DriveEntry *drive : mDrives) delete drive;
    mDrives.clear();
    return true;
}
