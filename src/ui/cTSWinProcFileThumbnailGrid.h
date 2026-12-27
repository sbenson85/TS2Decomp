#pragma once
#include "gz/cGZGimexFactory.h"
#include "gz/cIGZBuffer.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/ClassesRound3.h"
#include "rz/cRZString.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSWinProcGrid2.h"
#include "ui/cTSWinProcGridThumbnail.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// The pictures in a directory of the player's, to choose one for a custom painting (cTSWinProcCustomPaintingDialog). RVAs
// are 1.18.0.187.

// One picture file (0x30 bytes): what the grid has read of it so far, good for as long as the file does not change.
class cPictureFile {
public:
    cPictureFile() = default;                 // 0x7c45a1
    explicit cPictureFile(const cRZString &path) { SetFile(path); } // 0x7c455b
    cPictureFile(const cPictureFile &) = default; // 0x7c44ee
    ~cPictureFile();                          // 0x7c4696

    const cRZString &GetPath() const { return mPath; }

    // 0x7c5104: the file at `path` from now on. What was read is kept when it is the same file, unchanged.
    void Update(const cRZString &path);

    int32_t GetFileSize() const; // 0x7c4b67: in bytes, -1 without the file
    // 0x7c5561: asks `loader` for the picture's width and height, unless they are known.
    void ReadSize(cIGZGimexFactory *loader);
    int32_t GetWidth() const { return mWidth; }   // 0 while not read
    int32_t GetHeight() const { return mHeight; }

    // 0x7c4bc9: the whole picture drawn in an image of that size, not counted; null when the file is gone.
    cIGZBuffer *GetThumbnail(int32_t width, int32_t height);

private:
    void SetFile(const cRZString &path); // 0x7c4c43
    void Clear();                        // 0x7c4a0b
    void ForgetSize();                   // 0x7c4a66
    bool IsSizeUnknown() const { return mWidth == 0 || mHeight == 0; } // 0x7c4ca0
    void DrawThumbnail(int32_t width, int32_t height);                 // 0x7c4f38

    cRZString mPath;                         // +0x00
    uint32_t mTime = 0;                      // +0x20: when the file was last changed; 0 without a file
    cRZAutoRefCount<cIGZBuffer> mThumbnail; // +0x24
    int32_t mWidth = 0;                      // +0x28: the picture's own size
    int32_t mHeight = 0;                     // +0x2c
};
static_assert(sizeof(cPictureFile) == 0x30, "size");

// cTSWinProcFileThumbnail (iid 0x50ede660, 0x24 bytes, vtable 0xe011e0, 31 slots): one picture of the grid below, or the
// sign that it is too big to be used. Its tooltip is the file's name.
//
// A real class. Only the grid makes one.
class cTSWinProcFileThumbnail : public cTSWinProcGridThumbnail {
public:
    static constexpr uint32_t kIID = 0x50ede660;
    static constexpr uint32_t kSize = 0x24;
    static constexpr uint32_t kOriginalVTable = 0xe011e0;

    static constexpr uint32_t kNoItem = 0xffffffff;
    enum Control : uint32_t { kMask = 1, kTooBigSign = 6 };

    static const void *OwnVTable();

    cTSWinProcFileThumbnail();                    // 0x7c45d4
    ~cTSWinProcFileThumbnail() noexcept override; // 0x7c46e1 (deleting: 0x7c47e7)

    bool QueryInterface(uint32_t riid, void **ppv) override;                      // slot 0, 0x7c4d56
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7c563f: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7c56d0: detached
    uint32_t GetItemId() override { return mIndex; }                              // slot 25, folded 0x15e550

    // slot 30, 0x7c4dbe: shows `file`, the grid's item `index`; nothing for kNoItem.
    virtual void SetFile(cPictureFile *file, uint32_t index, bool isTooBig);

    cRZAutoRefCount<cIGZWinBitmap> mMask;       // +0x14
    cRZAutoRefCount<cIGZWinBitmap> mTooBigSign; // +0x18
    cRZAutoRefCount<cIGZBuffer> mMaskImage;     // +0x1c: the picture is cut to it
    uint32_t mIndex = kNoItem;                  // +0x20
};
static_assert(sizeof(cTSWinProcFileThumbnail) == cTSWinProcFileThumbnail::kSize, "size");

extern "C" const uint8_t cTSWinProcFileThumbnail_Constructor; // 0x7c45d4
extern "C" const uint8_t cTSWinProcFileThumbnail_Destructor;  // 0x7c46e1
extern "C" const OwnedVTable ts2_cTSWinProcFileThumbnail_vftable;
inline const void *cTSWinProcFileThumbnail::OwnVTable() { return &ts2_cTSWinProcFileThumbnail_vftable; }

// cTSWinProcFileThumbnailGrid (iid 0x70ecc699, 0x1a0 bytes): the pictures in a directory. An item's id is its place in
// the list.
//   +0x000 cTSWinProcGrid2 (vtable 0xe010f8, 47 slots; +0x08 0xe011b8, +0x0c 0xe011cc)
//
// A real class. Only the custom painting dialogs make one.
class cTSWinProcFileThumbnailGrid : public cTSWinProcGrid2 {
public:
    static constexpr uint32_t kIID = 0x70ecc699;
    static constexpr uint32_t kSize = 0x1a0;
    static constexpr uint32_t kOriginalVTable = 0xe010f8;
    static constexpr uint32_t kOriginalGridVTable = 0xe011b8;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xe011cc;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();

    cTSWinProcFileThumbnailGrid();                    // 0x7c460e
    ~cTSWinProcFileThumbnailGrid() noexcept override; // 0x7c4751 (deleting: 0x7c4806)

    bool QueryInterface(uint32_t riid, void **ppv) override;    // slot 0, 0x7c4d80
    uint32_t GetItemCount() override;                           // slot 25, 0x7c4b6f
    bool PopulateCell(GridCell *cell, uint32_t index) override; // slot 27, 0x7c503d
    void ResetAndRefresh(bool rebuildLayout) override;          // slot 38, 0x7c4a34: no pictures any more
    cTSWinProcGridThumbnail *CreateThumbnail() override;        // slot 46, 0x7c4a6f

    // 0x7c4fda (eax-ignored: what the smart pointer's assignment leaves): reads the pictures' sizes
    void SetImageLoader(cIGZGimexFactory *loader) { mLoader = loader; }
    void SetMaxFileSize(uint32_t bytes) { mMaxFileSize = bytes; }              // folded 0x7c4ff0; 0 for any size
    void SetMaxWidth(int32_t width) { mMaxWidth = width; }                     // 0x7c4ffd; likewise
    void SetMaxHeight(int32_t height) { mMaxHeight = height; }                 // folded 0x53d980; likewise

    // 0x7c51ff: shows the files in `directory` that `filter` accepts (all without one), after the ones there are when
    // `append`. The same directory again looks for what has changed in it and keeps the selection.
    void SetDirectory(const cIGZString &directory, bool append, cTSImgFileFilter *filter);

    // 0x7c4b82: the path of the first file selected, and whether it is too big to be used; false without one.
    bool GetSelectedFile(cIGZString *path, bool *isTooBig);

    std::vector<cPictureFile> mFiles;           // +0x160
    cRZString mDirectory;                       // +0x16c: empty when files were added to it
    uint32_t mMaxFileSize = 0;                  // +0x18c
    int32_t mMaxWidth = 0;                      // +0x190
    int32_t mMaxHeight = 0;                     // +0x194
    // Unused: no function of the class touches it. DEVIATION(init): 0x7c460e leaves it as it was.
    uint32_t mUnidentifiedAfterMaxHeight = 0;   // +0x198
    cRZAutoRefCount<cIGZGimexFactory> mLoader; // +0x19c

private:
    void AddFiles(const cIGZString &directory, cTSImgFileFilter *filter); // 0x7c4828
    void Refresh(cTSImgFileFilter *filter);                               // 0x7c52d8
    uint32_t IndexOf(const cIGZString &path);                             // 0x7c4aa1: kNoItem for none
    bool SelectFile(const cIGZString &path, bool selected, bool keepExisting, bool scrollIntoView); // 0x7c500a
    bool IsTooBig(uint32_t index);                                        // 0x7c4caf
};
static_assert(sizeof(cTSWinProcFileThumbnailGrid) == cTSWinProcFileThumbnailGrid::kSize, "size");

extern "C" const uint8_t cTSWinProcFileThumbnailGrid_Constructor; // 0x7c460e
extern "C" const uint8_t cTSWinProcFileThumbnailGrid_Destructor;  // 0x7c4751
extern "C" const OwnedVTable ts2_cTSWinProcFileThumbnailGrid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcFileThumbnailGrid_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcFileThumbnailGrid_msgtarget_vftable;
inline const void *cTSWinProcFileThumbnailGrid::OwnVTable() { return &ts2_cTSWinProcFileThumbnailGrid_vftable; }
inline const void *cTSWinProcFileThumbnailGrid::OwnGridVTable() { return &ts2_cTSWinProcFileThumbnailGrid_grid_vftable; }
inline const void *cTSWinProcFileThumbnailGrid::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcFileThumbnailGrid_msgtarget_vftable;
}
