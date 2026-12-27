#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinProcNeighborhoodImportNameAndDescr.h"

#include <cstddef>
#include <cstdint>

class cIGZLegacyImage;
class cIGZPersistDBSegmentDirectoryFiles;
class cIGZPersistResourceManager;
class cIGZScriptableControlSet;
class cIGZWinBitmap;
class cIGZWinBtn;
class cITSWinListBox;

namespace ifaces {
class cIGZWin;
}

// cITSWinProcNeighborhoodImport (12 slots), which the neighbourhood chooser and the new-neighbourhood dialog use.
class cITSWinProcNeighborhoodImport : public cIGZUnknown {
public:
    enum Choice : uint32_t { kCancelled = 0, kCreate = 1 };

    // slot 3: loads the window of the dialog for this kind and category of neighbourhood; the script's controls go to
    // *controls.
    virtual bool Init(cIGZScriptableControlSet **controls, uint32_t kind, uint32_t category) = 0;
    virtual uint32_t Run() = 0;                               // slot 4: a Choice
    virtual bool GetTerrainFile(cIGZString *path) = 0;        // slot 5: false when it is empty
    virtual void GetName(cIGZString *name) = 0;               // slot 6
    virtual void GetDescription(cIGZString *description) = 0; // slot 7
    virtual cIGZUnknown *GetThumbnail() = 0;                  // slot 8
    virtual void GetTerrainType(cIGZString *type) = 0;        // slot 9
    virtual ifaces::cIGZWin *GetWindow() = 0;                 // slot 10
    virtual void Center() = 0;                                // slot 11: again, in the middle of the screen
};

// The dialog that lists the terrains of the city game in the player's SC4Terrains folder, with a picture of the selected
// one; accepting it asks for the rest (cTSWinProcNeighborhoodImportNameAndDescr). RVAs are 1.18.0.187.
//   +0x00 cRZWinProc4 (game vtable 0xe0268c, 27 slots)
//   +0x08 cITSWinProcNeighborhoodImport (game vtable 0xe026fc, 12 slots)
class cTSWinProcNeighborhoodImport : public cRZWinProc4, public cITSWinProcNeighborhoodImport {
public:
    static constexpr uint32_t kSize = 0x150;
    static constexpr uint32_t kOriginalVTable = 0xe0268c;
    static constexpr uint32_t kOriginalFaceVTable = 0xe026fc;
    static constexpr uint32_t kIID = 0x0d9a418a; // the name and description dialog's too

    static constexpr uint32_t kDefaultScript = 0x49001023;
    static constexpr uint32_t kScriptsWindow = 0xf08722aa; // of the index script: which script is for what

    // The controls of the script.
    static constexpr uint32_t kAcceptButton = 0xc2;
    static constexpr uint32_t kCancelButton = 0xc3;
    static constexpr uint32_t kPicture = 0xc4;
    static constexpr uint32_t kCaption = 0x100b;
    static constexpr uint32_t kList = 0x4000;
    static constexpr uint32_t kEmptyText = 0xadc2d13c; // instead of the rows, when there is no terrain

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcNeighborhoodImport();                    // 0x7d14be
    ~cTSWinProcNeighborhoodImport() noexcept override; // 0x7d160e (deleting destructor 0x7d1855)
    cTSWinProcNeighborhoodImport(const cTSWinProcNeighborhoodImport &) = delete;
    cTSWinProcNeighborhoodImport &operator=(const cTSWinProcNeighborhoodImport &) = delete;

    // cIGZUnknown, on both faces
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0 (folded 0x7d2496)
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    // slot 3, 0x7d1b21: Escape cancels, Enter accepts the selected terrain.
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override;
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7d35f1: finds the controls
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7d3fac: lets go of them
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x7d3d92
    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message);  // slot 25, 0x7d3a42
    virtual bool SetUpListBox(uint32_t id, uint32_t iid, void **out); // slot 26, 0x7d1de3: hands out `iid` of the list

    // cITSWinProcNeighborhoodImport (face +8)
    bool Init(cIGZScriptableControlSet **controls, uint32_t kind, uint32_t category) override; // slot 3, 0x7d1fdc
    uint32_t Run() override;                                                                   // slot 4, 0x7d2b4a
    bool GetTerrainFile(cIGZString *path) override;                                            // slot 5, 0x7d1fb9
    void GetName(cIGZString *name) override;                                                   // slot 6, 0x7d1f63
    void GetDescription(cIGZString *description) override;                                     // slot 7, 0x7d1f38
    cIGZUnknown *GetThumbnail() override; // slot 8 (folded 0x147770)
    void GetTerrainType(cIGZString *type) override;                                            // slot 9, 0x7d1fa2
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); }                            // slot 10 (folded 0x147a30)
    void Center() override;                                                                    // slot 11, 0x7d24e3

    void AskForNameAndDescription(); // 0x7d3007: and ends the dialog when they are accepted
    void FillList();                 // 0x7d31ce

    // 0x7d2679: the picture of the terrain `name` in the SC4Terrains folder, for a terrain type: the one its file is known
    // for, or the one chosen for it (mTerrainType). False, and nothing written, without that picture.
    bool LoadTerrainImage(const cIGZString *name, void **image, bool typeFromName);

    // 0x7d2259: the terrain type of a terrain file the city game came with. False, and nothing written, for any other.
    bool GetTerrainTypeOfFile(const cIGZString *fileName, cIGZString *type);

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;       // +0x0c
    cRZAutoRefCount<cIGZWinBtn> mAcceptButton;      // +0x10
    // +0x14: never set: only cleared (0x7d14f5) and released (0x7d1757, 0x7d3fbe)
    cRZAutoRefCount<cIGZUnknown> mUnidentified14;
    bool mRunning = false;                          // +0x18
    cRZAutoRefCount<cITSWinListBox> mList;          // +0x1c
    nhood_preview::ListParts mListParts;            // +0x20
    cRZAutoRefCount<cIGZLegacyImage> mDefaultImage; // +0x30 for a terrain without a picture
    cRZAutoRefCount<cIGZLegacyImage> mThumbnail;    // +0x34 of the accepted terrain
    cRZAutoRefCount<cIGZWinBitmap> mPicture;        // +0x38
    cRZAutoRefCount<cITSWinProcNeighborhoodImportNameAndDescr> mNameDialog; // +0x3c
    cRZAutoRefCount<cIGZScriptableControlSet> mNameDialogControls;          // +0x40
    nhood_preview::ListStyle mListStyle;            // +0x44
    cTSUIPropertyTable mProperties;                 // +0x68
    cRZString mTerrainFile;                         // +0x8c with its path
    cRZString mTerrainName;                         // +0xac the file's name without the extension
    cRZString mName;                                // +0xcc
    cRZString mDescription;                         // +0xec
    cRZString mTerrainType;                         // +0x10c
    cRZString mCaptionFormat;                       // +0x12c the script's, with a place for the kind of neighbourhood
    uint32_t mKind = 0;                             // +0x14c of neighbourhood, as Init was given it

private:
    void ShowCaption();
    void SelectTerrain(cRZString &fileName);
    bool CreateNameDialog();
    bool LoadImageFile(cIGZPersistResourceManager *manager, cIGZPersistDBSegmentDirectoryFiles *folder,
                       const cRZString &name, void **image);
};

static_assert(sizeof(cTSWinProcNeighborhoodImport) == cTSWinProcNeighborhoodImport::kSize, "size");
static_assert(offsetof(cTSWinProcNeighborhoodImport, mWindow) == 0x0c &&
                  offsetof(cTSWinProcNeighborhoodImport, mRunning) == 0x18 &&
                  offsetof(cTSWinProcNeighborhoodImport, mList) == 0x1c &&
                  offsetof(cTSWinProcNeighborhoodImport, mListParts) == 0x20 &&
                  offsetof(cTSWinProcNeighborhoodImport, mDefaultImage) == 0x30 &&
                  offsetof(cTSWinProcNeighborhoodImport, mNameDialog) == 0x3c &&
                  offsetof(cTSWinProcNeighborhoodImport, mListStyle) == 0x44 &&
                  offsetof(cTSWinProcNeighborhoodImport, mProperties) == 0x68 &&
                  offsetof(cTSWinProcNeighborhoodImport, mTerrainFile) == 0x8c &&
                  offsetof(cTSWinProcNeighborhoodImport, mTerrainName) == 0xac &&
                  offsetof(cTSWinProcNeighborhoodImport, mName) == 0xcc &&
                  offsetof(cTSWinProcNeighborhoodImport, mDescription) == 0xec &&
                  offsetof(cTSWinProcNeighborhoodImport, mTerrainType) == 0x10c &&
                  offsetof(cTSWinProcNeighborhoodImport, mCaptionFormat) == 0x12c &&
                  offsetof(cTSWinProcNeighborhoodImport, mKind) == 0x14c,
              "layout");

extern "C" const uint8_t cTSWinProcNeighborhoodImport_Constructor; // 0x7d14be

extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodImport_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodImport_face_vftable;
inline const void *cTSWinProcNeighborhoodImport::OwnVTable() { return &ts2_cTSWinProcNeighborhoodImport_vftable; }
inline const void *cTSWinProcNeighborhoodImport::OwnFaceVTable()
{
    return &ts2_cTSWinProcNeighborhoodImport_face_vftable;
}
