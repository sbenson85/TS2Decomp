// The picture files in a directory (src/ui/cTSWinProcFileThumbnailGrid.h). Built /O1 as the game's.
#include "ui/cTSWinProcFileThumbnailGrid.h"

#include "app/AppServices2.h"
#include "game/vtable.h"
#include "gz/cGZBuffer.h"
#include "gz/cRZCursor.h"
#include "ifaces/cIGZWin.h"
#include "rz/DirectoryScan.h"
#include "rz/PathFileOps.h"
#include "rz/StaticGetters.h"
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "ts/cTSCustomContentSupport.h"
#include "ui/CustomPaintingHelpers.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSUIPaintingService.h"

#pragma comment(linker, "/alternatename:_cTSWinProcFileThumbnail_Constructor=??0cTSWinProcFileThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcFileThumbnail_Destructor=??1cTSWinProcFileThumbnail@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFileThumbnail_vftable=??_7cTSWinProcFileThumbnail@@6B@")

#pragma comment(linker, "/alternatename:_cTSWinProcFileThumbnailGrid_Constructor=??0cTSWinProcFileThumbnailGrid@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcFileThumbnailGrid_Destructor=??1cTSWinProcFileThumbnailGrid@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFileThumbnailGrid_vftable=??_7cTSWinProcFileThumbnailGrid@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFileThumbnailGrid_grid_vftable=??_7cTSWinProcFileThumbnailGrid@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFileThumbnailGrid_msgtarget_vftable=??_7cTSWinProcFileThumbnailGrid@@6BcIGZMessageTarget@@@")

namespace {

constexpr uint32_t kColorFormat8888 = 9;
constexpr int32_t kModificationTime = 2; // PathFileTime's

ifaces::cIGZWin *WindowOf(cIGZWinBitmap *bitmap) { return static_cast<ifaces::cIGZWin *>(bitmap->GetWindow()); }

uint32_t TimeOf(const cRZString &path) { return PathFileTime(&path, kModificationTime); }

bool IsSamePath(const cRZString &path, const cRZString &other)
{
    cRZFileName name(path), otherName(other);
    return custom_content::SameFile(name, otherName);
}

// The full paths of the files in `directory` that `filter` accepts; all of them without a filter. False when there are no
// files at all.
bool ListPictures(const cRZString &directory, cTSImgFileFilter *filter, std::vector<cRZString> *paths)
{
    DirectoryScan scan(&directory, false, false, false);
    dscan::PathList files;
    if (!scan.ListFiles(&files) || files.empty()) return false;
    cRZFileName name(directory);
    for (const dscan::Path &file : files) {
        name.SetFileName(&file.s);
        cRZString path;
        name.GetFullPath(&path);
        if (!filter || filter->Accept(&path)) paths->push_back(path);
    }
    return true;
}

} // namespace

// ---- a file ----------------------------------------------------------------------------------------------------------

cPictureFile::~cPictureFile() = default;

void cPictureFile::SetFile(const cRZString &path)
{
    if (!cRZFile::PathExists(path)) {
        Clear();
        return;
    }
    mPath = static_cast<const cIGZString &>(path);
    mTime = TimeOf(path);
    mThumbnail = nullptr;
}

void cPictureFile::Update(const cRZString &path)
{
    if (!cRZFile::PathExists(path)) {
        Clear();
        return;
    }
    if (!mPath.IsEmpty() && IsSamePath(mPath, path) && mTime == TimeOf(path)) return;
    SetFile(path);
    ForgetSize();
}

void cPictureFile::Clear()
{
    mPath = "";
    mTime = 0;
    mThumbnail = nullptr;
    ForgetSize();
}

void cPictureFile::ForgetSize()
{
    mWidth = 0;
    mHeight = 0;
}

int32_t cPictureFile::GetFileSize() const { return static_cast<int32_t>(cRZFile::LengthOfPath(mPath)); }

void cPictureFile::ReadSize(cIGZGimexFactory *loader)
{
    if (!IsSizeUnknown()) return;
    ForgetSize();
    if (!loader || !cRZFile::PathExists(mPath)) return;
    uint32_t size[2] = {};
    loader->GetImageSize(mPath, size);
    mWidth = static_cast<int32_t>(size[0]);
    mHeight = static_cast<int32_t>(size[1]);
}

cIGZBuffer *cPictureFile::GetThumbnail(int32_t width, int32_t height)
{
    if (mTime == 0 || !cRZFile::PathExists(mPath)) {
        Clear();
        return nullptr;
    }
    const bool isChanged = mTime != TimeOf(mPath);
    const bool fits = mThumbnail && static_cast<int32_t>(mThumbnail->GetWidth()) == width &&
                      static_cast<int32_t>(mThumbnail->GetHeight()) == height;
    if (isChanged) ForgetSize();
    if (isChanged || !fits) DrawThumbnail(width, height);
    return mThumbnail.Get();
}

void cPictureFile::DrawThumbnail(int32_t width, int32_t height)
{
    mTime = TimeOf(mPath);
    if (mThumbnail && (static_cast<int32_t>(mThumbnail->GetWidth()) != width ||
                       static_cast<int32_t>(mThumbnail->GetHeight()) != height)) {
        mThumbnail = nullptr;
    }
    if (!mThumbnail) {
        GZCOM()->GetClassObject(cGZBuffer::kClassId, cIGZBuffer::kIid, mThumbnail.AsPPVoid());
        mThumbnail->Init(width, height, kColorFormat8888, ColorFormatBits(kColorFormat8888));
    }
    custom_painting::LoadPictureThumbnail(mPath, mThumbnail.Get(), 0);
}

// ---- a cell ----------------------------------------------------------------------------------------------------------

cTSWinProcFileThumbnail::cTSWinProcFileThumbnail() {}

cTSWinProcFileThumbnail::~cTSWinProcFileThumbnail() noexcept {}

bool cTSWinProcFileThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv || riid != kIID) return cTSWinProcGridThumbnail::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

bool cTSWinProcFileThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcGridThumbnail::OnGenMessage5(window, message)) return false;
    mWindow->GetChildInterface(kMask, cIGZWinBitmap::kIID, mMask.AsPPVoid());
    mWindow->GetChildInterface(kTooBigSign, cIGZWinBitmap::kIID, mTooBigSign.AsPPVoid());
    if (mMask) mMask->GetImage(cIGZBuffer::kIid, mMaskImage.AsPPVoid());
    return true;
}

bool cTSWinProcFileThumbnail::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mMask = nullptr;
    mMaskImage = nullptr;
    mTooBigSign = nullptr;
    mIndex = kNoItem;
    return cTSWinProcGridThumbnail::OnGenMessage6(window, message);
}

void cTSWinProcFileThumbnail::SetFile(cPictureFile *file, uint32_t index, bool isTooBig)
{
    mIndex = index;
    if (!mWindow || index == kNoItem) {
        WindowOf(mPicture.Get())->Hide();
        return;
    }

    if (mButton) {
        cRZString name;
        cRZFileName(file->GetPath()).GetFileName(&name);
        SetTooltip(&name);
    }
    if (!mPicture) return;

    ifaces::cIGZWin *const frame = WindowOf(mPicture.Get());
    ifaces::cIGZWin *const sign = WindowOf(mTooBigSign.Get());
    const cRZAutoRefCount<cIGZBuffer> picture(isTooBig ? nullptr
                                                       : file->GetThumbnail(frame->GetWidth(), frame->GetHeight()));
    if (picture) {
        sign->Hide();
        if (mMaskImage) ui_image::ApplyAlphaMask(mMaskImage.Get(), picture.Get());
        mPicture->SetImage(As<cIGZLegacyImage>(picture.Get()));
        frame->Invalidate();
        frame->SetVisible(true);
    } else {
        frame->Hide();
        sign->SetVisible(true);
    }
}

// ---- the grid --------------------------------------------------------------------------------------------------------

cTSWinProcFileThumbnailGrid::cTSWinProcFileThumbnailGrid() {}

cTSWinProcFileThumbnailGrid::~cTSWinProcFileThumbnailGrid() noexcept {}

bool cTSWinProcFileThumbnailGrid::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIID) return cTSWinProcGrid2::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

uint32_t cTSWinProcFileThumbnailGrid::GetItemCount() { return static_cast<uint32_t>(mFiles.size()); }

cTSWinProcGridThumbnail *cTSWinProcFileThumbnailGrid::CreateThumbnail() { return new cTSWinProcFileThumbnail; }

bool cTSWinProcFileThumbnailGrid::PopulateCell(GridCell *cell, uint32_t index)
{
    if (!cell->mWinProc || index >= GetItemCount()) return false;
    cRZAutoRefCount<cTSWinProcFileThumbnail> thumbnail;
    if (!cell->mWinProc->QueryInterface(cTSWinProcFileThumbnail::kIID, thumbnail.AsPPVoid())) return false;
    cPictureFile &file = mFiles[index];
    if (mMaxWidth != 0 || mMaxHeight != 0) file.ReadSize(mLoader.Get());
    thumbnail->SetFile(&file, index, IsTooBig(index));
    return true;
}

void cTSWinProcFileThumbnailGrid::ResetAndRefresh(bool rebuildLayout)
{
    mFiles.clear();
    mDirectory = "";
    cTSWinProcGrid2::ResetAndRefresh(rebuildLayout);
}

void cTSWinProcFileThumbnailGrid::SetDirectory(const cIGZString &directory, bool append, cTSImgFileFilter *filter)
{
    const bool isSame = IsSamePath(mDirectory, cRZString(directory));
    if (!isSame && append) {
        AddFiles(directory, filter);
    } else {
        if (!isSame) {
            ResetAndRefresh(false);
            mDirectory = directory;
        }
        Refresh(filter);
    }
    mCurrentPage = 0;
    UpdateLayout();
}

void cTSWinProcFileThumbnailGrid::AddFiles(const cIGZString &directory, cTSImgFileFilter *filter)
{
    cRZString source(directory);
    if (source.IsEmpty() || !as2::DirectoryExists(&source)) return;
    std::vector<cRZString> paths;
    if (!ListPictures(source, filter, &paths)) return;
    mDirectory = "";
    for (const cRZString &path : paths) mFiles.push_back(cPictureFile(path));
}

void cTSWinProcFileThumbnailGrid::Refresh(cTSImgFileFilter *filter)
{
    std::vector<cRZString> paths;
    if (mDirectory.IsEmpty() || !as2::DirectoryExists(&mDirectory) || !ListPictures(mDirectory, filter, &paths)) {
        ResetAndRefresh(false);
        return;
    }

    const bool hadSelection = !mSelectedIds.empty();
    std::vector<cRZString> selected;
    for (const uint32_t id : mSelectedIds) {
        if (id < GetItemCount()) selected.push_back(mFiles[id].GetPath());
    }

    for (size_t i = 0; i < paths.size(); ++i) {
        if (i < mFiles.size()) {
            mFiles[i].Update(paths[i]);
        } else {
            mFiles.push_back(cPictureFile(paths[i]));
        }
    }
    if (paths.size() < mFiles.size()) mFiles.resize(paths.size());

    // The same files again, where they are now.
    if (!hadSelection) return;
    ClearSelection();
    // DEVIATION(ub-fix): 0x7c52d8 takes as many paths as there were ids selected, past the end of its list when one of
    // them was no file's.
    for (const cRZString &path : selected) SelectFile(path, true, true, false);
    ScrollToFirstSelected();
}

uint32_t cTSWinProcFileThumbnailGrid::IndexOf(const cIGZString &path)
{
    const cRZString wanted(path);
    for (uint32_t i = 0; i < GetItemCount(); ++i) {
        if (IsSamePath(wanted, mFiles[i].GetPath())) return i;
    }
    return cTSWinProcFileThumbnail::kNoItem;
}

bool cTSWinProcFileThumbnailGrid::SelectFile(const cIGZString &path, bool selected, bool keepExisting, bool scrollIntoView)
{
    const uint32_t index = IndexOf(path);
    return index != cTSWinProcFileThumbnail::kNoItem && SetItemSelected(index, selected, keepExisting, scrollIntoView);
}

bool cTSWinProcFileThumbnailGrid::GetSelectedFile(cIGZString *path, bool *isTooBig)
{
    const uint32_t index = GetFirstSelectedId();
    if (index == cTSWinProcFileThumbnail::kNoItem || index >= GetItemCount()) return false;
    *path = mFiles[index].GetPath();
    *isTooBig = IsTooBig(index);
    return true;
}

bool cTSWinProcFileThumbnailGrid::IsTooBig(uint32_t index)
{
    if (index >= GetItemCount()) return false;
    const cPictureFile &file = mFiles[index];
    if (mMaxFileSize != 0 && static_cast<uint32_t>(file.GetFileSize()) > mMaxFileSize) return true;
    if (!mLoader) return false; // the pictures' sizes were not read
    return (mMaxWidth > 0 && file.GetWidth() > mMaxWidth) || (mMaxHeight > 0 && file.GetHeight() > mMaxHeight);
}
