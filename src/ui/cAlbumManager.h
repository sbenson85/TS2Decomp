#pragma once
#include "gz/cGZScriptableControlSet.h" // cIGZScriptableControlSet
#include "gz/PadSlots.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZWin.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/ClassesRound4.h" // cTSUIService
#include "rz/GameAllocator.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZString.h"
#include "ts/cITSDataContainer.h"
#include "ts/cTSEffectsManager.h" // cITSVisualEffect
#include "ui/cITSWinProcViewStoryNeighborhoodWelcome.h"
#include "ui/cTSAlbumLoader.h"    // cIAlbum, cIAlbumEntry

#include <cstddef>
#include <cstdint>
#include <list>
#include <set>
#include <vector>

class cITSNeighborhoodInfo;
struct cGZRect;

// The storytelling albums (the "Storytelling" folder of a neighbourhood): one "webentry_<id>.xml" per family, lot or
// neighbourhood, and the snapshots and thumbnails the album's entries name. RVAs are 1.18.0.187.
namespace nTSUI {

class cITSWinProcViewStoryAlbum; // the album viewer (ui/cTSWinProcViewStoryAlbum.h)

// The album manager's own interface (iid 0xac758b34): the UI service manager's album service.
class cIAlbumManager : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xac758b34;
    static constexpr uint32_t kNoAlbum = 0xffffffff;

    virtual cRZString *GetUserDirectory() = 0;                   // slot 3, folded 0x237d60
    virtual cRZString *GetNeighborhoodDirectory() = 0;           // slot 4, folded 0x4e4420
    virtual bool SelectAlbum(uint32_t id) = 0;                   // slot 5, 0x60cb43
    virtual cIAlbum *GetCurrentAlbum() = 0;                 // slot 6, folded 0x254bb0
    virtual uint32_t GetSelectedContextId() = 0;                 // slot 7, folded 0x2309ea
    virtual bool CreateAlbum(uint32_t id) = 0;                   // slot 8, 0x6094ae
    virtual bool DeleteAlbum(uint32_t id) = 0;                   // slot 9, 0x609967
    virtual bool SaveAlbum() = 0;                                // slot 10, 0x60c38a
    // Slots 11 and 12 do nothing (folded 0x300a0, ret 4, and 0x377e0, ret 12).
    virtual void UnidentifiedSlot11(uint32_t) = 0;               // slot 11
    virtual void UnidentifiedSlot12(uint32_t, uint32_t, uint32_t) = 0; // slot 12
    virtual uint32_t CreateEntry(uint32_t albumId) = 0;          // slot 13, 0x608e6f
    virtual bool SelectContextAlbum() = 0;                       // slot 14, 0x60d70e
    virtual uint32_t GetContextAlbumId() = 0;                    // slot 15, 0x60a85c
    virtual void ShowFirstUseMessage() = 0;                      // slot 16, 0x60ce0d
    virtual cIGZWin *GetCaptureWindow() = 0;                     // slot 17, folded 0x24bdb0
    virtual bool StartCapture(uint32_t mode, int32_t arg) = 0;   // slot 18, 0x60aff1
    virtual bool StopCapture() = 0;                              // slot 19, 0x609486
    virtual bool HasCapturedFile() = 0;                          // slot 20, 0x60a94d
    virtual bool GetCapturedFilePath(cIGZString *out) = 0;       // slot 21, 0x60a92c
    virtual bool IsCaptureActive() = 0;                          // slot 22, folded 0x156180
    virtual bool AddSnapshot(const char *path, const cGZRect *bounds, uint32_t quality) = 0; // slot 23, 0x60993f
    // Slot 24 does nothing and answers true (folded 0x148260, ret 4): what is left of the album viewer's "Teleport"
    // button, which is never shown (0x6118f7).
    virtual bool UnidentifiedSlot24(ifaces::cIGZWin *window) = 0; // slot 24
};

// cAlbumManager (0x154 bytes; game vtables 0xde11f8 at +0, 0xde1218 at +8, 0xde1280 at +0xc, 0xde1294 at +0x10; created by
// the UI COM director's factory 0x60a622). cAlbumManagerMessages.cpp has DoMessage, cAlbumManagerCamera.cpp the camera,
// cAlbumManagerFolders.cpp the moving and renaming of albums, and cAlbumManagerImages.cpp the pictures' files.
class cAlbumManager : public cTSUIService,
                      public cIAlbumManager,
                      public cIGZMessageTarget2,
                      public cITSDataContainer {
public:
    static constexpr uint32_t kOriginalVTable = 0xde11f8;
    static constexpr uint32_t kOriginalAlbumVTable = 0xde1218;
    static constexpr uint32_t kOriginalTargetVTable = 0xde1280;
    static constexpr uint32_t kOriginalContainerVTable = 0xde1294;
    static constexpr uint32_t kDataContainerIid = 0x8db5bf48;

    // The album of a lot nobody lives on, and of any mode but the lot and the neighbourhood view.
    static constexpr uint32_t kDefaultAlbumId = 0xece5bbe0;

    // TakePicture and SnapPicture: the quality (of 100) of a picture that asks for no other, and as a quality or size, the
    // player's own setting.
    static constexpr uint32_t kBestQuality = 90;
    static constexpr uint32_t kPlayersChoice = 0xffffffff;

    // The special effects of a capture (mCaptureArgument).
    enum CameraEffect : int32_t {
        kEffectBloom = 1,
        kEffectFilmGrain = 2,
        kEffectLetterbox = 4,
        kEffectVignette = 8,
        kEffectSketch = 0x10, // drawn into the finished picture; the others are the scene's post-processing
    };

    cAlbumManager();                          // 0x608881
    ~cAlbumManager() noexcept override;       // 0x608c25 (deleting 0x608e4d)
    cAlbumManager(const cAlbumManager &) = delete;
    cAlbumManager &operator=(const cAlbumManager &) = delete;

    // 0x60a622: a new manager's album face, for the COM director.
    static cIAlbumManager *__cdecl Create();

    bool QueryInterface(uint32_t riid, void **out) override; // 0x60b1b0
    uint32_t AddRef() override { return cTSUIService::AddRef(); }
    uint32_t Release() override { return cTSUIService::Release(); }

    // cITSUIService
    bool Init() override;                     // 0x60aa89
    bool Shutdown() override;                 // 0x60cffe

    // cIAlbumManager
    cRZString *GetUserDirectory() override { return &mUserDirectory; }
    cRZString *GetNeighborhoodDirectory() override { return &mNeighborhoodDirectory; }
    bool SelectAlbum(uint32_t id) override;
    cIAlbum *GetCurrentAlbum() override { return mCurrentAlbum.Get(); }
    uint32_t GetSelectedContextId() override { return mSelectedContextId; }
    bool CreateAlbum(uint32_t id) override;
    bool DeleteAlbum(uint32_t id) override;
    bool SaveAlbum() override;
    void UnidentifiedSlot11(uint32_t) override {}
    void UnidentifiedSlot12(uint32_t, uint32_t, uint32_t) override {}
    uint32_t CreateEntry(uint32_t albumId) override;
    bool SelectContextAlbum() override;
    uint32_t GetContextAlbumId() override;
    void ShowFirstUseMessage() override;
    cIGZWin *GetCaptureWindow() override { return mCaptureWindow.Get(); }
    bool StartCapture(uint32_t mode, int32_t arg) override;
    bool StopCapture() override;
    bool HasCapturedFile() override;
    bool GetCapturedFilePath(cIGZString *out) override;
    bool IsCaptureActive() override { return mCaptureActive; }
    // 0x60993f: the picture at `path` becomes the current family's or neighbourhood's album's next snapshot.
    bool AddSnapshot(const char *path, const cGZRect *bounds, uint32_t quality) override;
    bool UnidentifiedSlot24(ifaces::cIGZWin *) override { return true; }

    // cIGZMessageTarget2
    bool DoMessage(void *message) override; // 0x609ae3

    // cITSDataContainer
    bool CollectReferenced(ifaces::cITSDataImportExportContext *) override { return false; }
    bool Export(ifaces::cITSDataImportExportContext *) override { return true; }
    bool Import(ifaces::cITSDataImportExportContext *context) override; // 0x60b205

    // 0x609408 (ret 4): whether the neighbourhood's directory has the album's file.
    bool AlbumExists(uint32_t id) const;
    // 0x60aaac (ret 4): makes the album in the neighbourhood's file for `id` the current one. False when it does not load:
    // there is no current album then.
    bool LoadAlbumById(uint32_t id);

    // What DoMessage's cases do.

    // 0x608fa2: the family Create-A-Sim edits gets its picture, on the background file, as the album's next snapshot. False
    // without the background.
    bool AddFamilyPortrait();
    // 0x60a4e2 and 0x609a7b: switches the post-processing effects on, where the settings allow it for the camera's special
    // effects (the answer), and off.
    bool EnableCameraEffects();
    void DisableCameraEffects();
    // 0x60cc60: the special effects of the running capture (mCaptureArgument), set up for the next picture.
    void ApplyCameraEffects();
    // 0x60a20a (ret 0x14): takes the picture, `width` by `height` pixels: the whole screen, which joins the album, or with
    // `cropToFrame` what the capture window's frame shows. `copyTo`, when given, is a path that gets a copy. Always true.
    bool TakePicture(const cIGZString *copyTo, uint32_t quality, uint32_t width, uint32_t height, bool cropToFrame);
    // 0x60d08d (ret 0x10): the camera's shutter: the flash and its sound, the first use's help text, then the picture and
    // the message that it is there. `copyTo` (a picture for someone else) has none of the rest. `quality` and `size`
    // (0 to 2) can be kPlayersChoice. Always true.
    bool SnapPicture(const cIGZString *copyTo, bool capturing, uint32_t quality, uint32_t size);
    // 0x60a962 (ret 0xc): SnapPicture, with an object that must not be in the picture hidden for it.
    void SnapPictureWithoutMarker(const cIGZString *copyTo, uint32_t quality, uint32_t size);
    // 0x60cec3: opens the album viewer on the context's album, the game paused while the album is saved.
    void ShowAlbum();
    // 0x60a6c4 (ret 4): the album ids of the current neighbourhood: its number and its families' ids.
    void CollectAlbumIds(std::set<uint32_t> *ids);
    // 0x60abb4: moves the pictures and albums of the current neighbourhood from the user's folder to its own, once.
    void MoveAlbumsToNeighborhood();
    // 0x60afac: RenumberAlbum for every neighbourhood of kind 1.
    void RenumberAlbums();
    // 0x60c13b (ret 4): gives the album in the neighbourhood's folder the neighbourhood's own number.
    void RenumberAlbum(cITSNeighborhoodInfo *info);
    // 0x60bb0f (ret 0xc): renames an album's pictures, and their names and the id in the album's text, from `oldId` to
    // `newId`. The album's file has its new name already.
    void RenameAlbumPictures(const cIGZString *filePrefix, uint32_t oldId, uint32_t newId);

    // UNKNOWN (+0x14 to +0x6c): the constructor (0x608881) zeroes or empties them and the destructor releases them; no
    // function written here, nor Shutdown or DoMessage itself, reads or writes one.
    uint32_t mUnidentified14 = 0;                                       // +0x14
    std::list<cRZString> mUnidentified18;                               // +0x18
    cRZAutoRefCount<cIGZUnknown> mUnidentified20;                       // +0x20
    cRZAutoRefCount<cIGZUnknown> mUnidentified24;                       // +0x24
    cRZAutoRefCount<cIGZUnknown> mUnidentified28;                       // +0x28
    std::vector<cRZAutoRefCount<cIGZUnknown>, GZServiceAllocator<cRZAutoRefCount<cIGZUnknown>>> mUnidentified2c; // +0x2c
    std::vector<uint32_t, GZServiceAllocator<uint32_t>> mUnidentified38; // +0x38
    uint32_t mUnidentified44 = 0;                                       // +0x44
    cRZString mUnidentified48;                                          // +0x48
    cRZAutoRefCount<cIGZUnknown> mUnidentified68;                       // +0x68
    cRZAutoRefCount<cIGZUnknown> mUnidentified6c;                       // +0x6c

    cRZAutoRefCount<cIAlbum> mCurrentAlbum;                        // +0x70
    cRZString mUserDirectory;                                           // +0x74: application option 0x8ce431ee
    cRZString mNeighborhoodDirectory;                                   // +0x94: DoMessage sets it as a neighbourhood loads
    cRZAutoRefCount<cITSWinProcViewStoryAlbum> mViewStoryAlbum;         // +0xb4
    cRZAutoRefCount<cIGZUnknown> mViewStoryAlbumWindow;                 // +0xb8: the control set of its window
    cRZAutoRefCount<cITSWinProcViewStoryNeighborhoodWelcome> mNeighborhoodWelcome; // +0xbc
    cRZAutoRefCount<cIGZScriptableControlSet> mCaptureControls;         // +0xc0
    cRZAutoRefCount<cIGZWin> mCaptureWindow;                            // +0xc4
    cRZAutoRefCount<cITSVisualEffect> mCameraFlash;                     // +0xc8: no new picture while it runs
    bool mCaptureActive = false;                                        // +0xcc
    bool mPictureInProgress = false;                                    // +0xcd: until the screen grabber's message
    cRZString mCapturedFile;                                            // +0xd0: DoMessage copies the finished capture's path
    // DEVIATION(init): 0x608881 leaves both unset; StartCapture sets them before it reads them.
    uint32_t mCaptureMode = 0;                                          // +0xf0
    int32_t mCaptureArgument = 0;                                       // +0xf4: CameraEffect bits
    // Unused: 0x608881 clears it, Shutdown (0x60cffe) and 0x608c25 release it, and none of the class's 40 functions
    // sets it.
    cRZAutoRefCount<cIGZUnknown> mUnidentifiedf8;                       // +0xf8
    uint32_t mLotNumber = 0;                                            // +0xfc: the lot mLotName is refreshed from
    cRZString mLotName;                                                 // +0x100
    uint32_t mSelectedContextId = 0;                                    // +0x120: the album SelectContextAlbum chose
    cRZString mFamilyName;                                              // +0x124
    // Unused, as mUnidentifiedf8.
    cRZAutoRefCount<cIGZUnknown> mUnidentified144;                      // +0x144
    MessageIdSet mMessageIds;                                           // +0x148
    bool mCameraHelpShown = false;                                      // +0x150
    bool mNeighborhoodMessageShown = false;                             // +0x151
    bool mLotMessageShown = false;                                      // +0x152
};

static_assert(sizeof(cAlbumManager) == 0x154);
static_assert(offsetof(cAlbumManager, mUnidentified14) == 0x14);
static_assert(offsetof(cAlbumManager, mUnidentified18) == 0x18);
static_assert(offsetof(cAlbumManager, mUnidentified2c) == 0x2c);
static_assert(offsetof(cAlbumManager, mUnidentified38) == 0x38);
static_assert(offsetof(cAlbumManager, mUnidentified48) == 0x48);
static_assert(offsetof(cAlbumManager, mCurrentAlbum) == 0x70);
static_assert(offsetof(cAlbumManager, mUserDirectory) == 0x74);
static_assert(offsetof(cAlbumManager, mNeighborhoodDirectory) == 0x94);
static_assert(offsetof(cAlbumManager, mNeighborhoodWelcome) == 0xbc);
static_assert(offsetof(cAlbumManager, mCaptureControls) == 0xc0);
static_assert(offsetof(cAlbumManager, mCaptureWindow) == 0xc4);
static_assert(offsetof(cAlbumManager, mCaptureActive) == 0xcc);
static_assert(offsetof(cAlbumManager, mCapturedFile) == 0xd0);
static_assert(offsetof(cAlbumManager, mCaptureMode) == 0xf0);
static_assert(offsetof(cAlbumManager, mLotNumber) == 0xfc);
static_assert(offsetof(cAlbumManager, mLotName) == 0x100);
static_assert(offsetof(cAlbumManager, mSelectedContextId) == 0x120);
static_assert(offsetof(cAlbumManager, mFamilyName) == 0x124);
static_assert(offsetof(cAlbumManager, mMessageIds) == 0x148);
static_assert(offsetof(cAlbumManager, mLotMessageShown) == 0x152);

// 0x60a78c (__cdecl): the id in an album's file name ("webentry_<8 hex digits>.xml"; `path` may have a directory). 0 when
// the whole path is shorter than a prefix and an id.
uint32_t __cdecl AlbumIdFromFilename(const cRZString *path);

// 0x75fcb0 (__cdecl): the two numbers of an image's file name, "<kind>_<id>_<index>.<extension>" (hexadecimal). False, and
// both outs left alone, when a separator is missing.
bool __cdecl ParseImageFilename(const cIGZString *name, uint32_t *id, uint32_t *index);

// 0x75f7c7 and 0x75fb15 (__cdecl, always true): "snapshot_<id>_<index>.jpg" and "thumbnail_<id>_<index>.jpg" into `out`,
// with the current neighbourhood's kind letter in front when `withKind` is set.
bool __cdecl FormatSnapshotFilename(uint32_t id, uint32_t index, cIGZString *out, bool withKind);
bool __cdecl FormatThumbnailFilename(uint32_t id, uint32_t index, cIGZString *out, bool withKind);

// 0x75fc52 (__cdecl): the letter for the current neighbourhood's kind ("f", "m" and "t" for the holiday destinations of
// kinds 5, 6 and 7, "n" for any other). False, and `out` left alone, without a neighbourhood.
bool __cdecl GetNeighborhoodKindLetter(cIGZString *out);

// 0x743e2d (__cdecl): shows `text` in the main toolbar's message box, titled with the application's name.
void __cdecl ShowMessageBox(const cIGZString *text);

// The original's entry points.
struct cAlbumManagerAdapters {
    static void *__fastcall DeletingDestructor(cAlbumManager *self, void *, uint32_t flags);
    static void __fastcall Destruct(cAlbumManager *self, void *);
    static bool __fastcall QueryInterface(cAlbumManager *self, void *, uint32_t riid, void **out);
    static bool __fastcall Init(cAlbumManager *self, void *);
    static cAlbumManager *__fastcall Construct(void *memory, void *);
    static bool __fastcall Shutdown(cAlbumManager *self, void *);
    static bool __fastcall AddSnapshot(cIAlbumManager *face, void *, const char *path, const cGZRect *bounds,
                                       uint32_t quality);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
    static bool __fastcall SelectAlbum(cIAlbumManager *face, void *, uint32_t id);
    static bool __fastcall CreateAlbum(cIAlbumManager *face, void *, uint32_t id);
    static bool __fastcall DeleteAlbum(cIAlbumManager *face, void *, uint32_t id);
    static bool __fastcall SaveAlbum(cIAlbumManager *face, void *);
    static uint32_t __fastcall CreateEntry(cIAlbumManager *face, void *, uint32_t albumId);
    static bool __fastcall SelectContextAlbum(cIAlbumManager *face, void *);
    static uint32_t __fastcall GetContextAlbumId(cIAlbumManager *face, void *);
    static void __fastcall ShowFirstUseMessage(cIAlbumManager *face, void *);
    static bool __fastcall StartCapture(cIAlbumManager *face, void *, uint32_t mode, int32_t arg);
    static bool __fastcall StopCapture(cIAlbumManager *face, void *);
    static bool __fastcall HasCapturedFile(cIAlbumManager *face, void *);
    static bool __fastcall GetCapturedFilePath(cIAlbumManager *face, void *, cIGZString *out);
    static bool __fastcall Import(cITSDataContainer *face, void *, ifaces::cITSDataImportExportContext *context);
    static bool __fastcall AlbumExists(const cAlbumManager *self, void *, uint32_t id);
};

} // namespace nTSUI
