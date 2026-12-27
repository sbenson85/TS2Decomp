#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"
#include "ui/VacationDialogParts.h"
#include "ui/cTSUIPropertyTable.h"

#include <cstddef>
#include <cstdint>

class cIGZLegacyImage;
class cIGZScriptableControlSet;
class cIGZWinBitmap;
class cIGZWinProcHost;
class cIGZWinTextEdit;
class cITSNeighborhoodInfo;
class cITSWinListBox;

namespace ifaces {
class cIGZWin;
}

// cITSWinProcSubNeighborhoodPreview (iid 0xad98fa6a, 4 slots).
class cITSWinProcSubNeighborhoodPreview : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xad98fa6a;

    // slot 3: lets the player choose one of the neighbourhoods attached to `parent` of that kind (and category, for kind
    // 4); the chosen one, or null.
    virtual cITSNeighborhoodInfo *Choose(cITSNeighborhoodInfo *parent, uint32_t kind, int32_t category) = 0;
};

// The dialog that lists the sub-neighbourhoods of a neighbourhood (its downtowns, universities, shopping districts or
// holiday places) with the picture and the story of the selected one; the story can be edited. RVAs are 1.18.0.187.
//   +0x00 cRZWinProc4 (game vtable 0xe03588, 26 slots)
//   +0x08 cITSWinProcSubNeighborhoodPreview (game vtable 0xe035f4, 4 slots)
class cTSWinProcSubNeighborhoodPreview : public cRZWinProc4, public cITSWinProcSubNeighborhoodPreview {
public:
    static constexpr uint32_t kSize = 0x7c;
    static constexpr uint32_t kOriginalVTable = 0xe03588;
    static constexpr uint32_t kOriginalFaceVTable = 0xe035f4;

    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kCommandRowSelected = 0x1949781a; // param2 the list box's window
    static constexpr uint32_t kMessageEditKey = 0x9b1552d5;     // param2 the key

    // The script that names the others by kind and category, and its window with the names.
    static constexpr uint32_t kIndexScript = 0xcc870a1b;
    static constexpr uint32_t kIndexWindow = 0x70881522;
    static constexpr uint32_t kDefaultImage = 0xccc30155;

    // The controls of the script.
    static constexpr uint32_t kAcceptButton = 0xc2;
    static constexpr uint32_t kCancelButton = 0xc3;
    static constexpr uint32_t kPicture = 0x2001;
    static constexpr uint32_t kDescription = 0x2002;
    static constexpr uint32_t kTitle = 0x2003;
    static constexpr uint32_t kList = 0x2007;
    static constexpr uint32_t kProperties = 0xcccc;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcSubNeighborhoodPreview();                    // 0x7db721
    ~cTSWinProcSubNeighborhoodPreview() noexcept override; // 0x7db7a5 (deleting destructor 0x7db89b)
    cTSWinProcSubNeighborhoodPreview(const cTSWinProcSubNeighborhoodPreview &) = delete;
    cTSWinProcSubNeighborhoodPreview &operator=(const cTSWinProcSubNeighborhoodPreview &) = delete;

    // cIGZUnknown, on both faces
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0 (folded 0x7cf578)
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    // slot 3, 0x7db8ba: Escape cancels, Enter accepts, and Enter in the text goes back to the dialog.
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override;
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7dbfc0: finds the controls
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7dc50d: lets go of them
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x7dc31d
    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message);  // slot 25, 0x7dc2df

    // cITSWinProcSubNeighborhoodPreview (face +8)
    cITSNeighborhoodInfo *Choose(cITSNeighborhoodInfo *parent, uint32_t kind, int32_t category) override; // slot 3, 0x7dbabf

    void CommitDescription();                               // 0x7dbf9d: the edited story goes to the selected one
    bool SetUpListBox(uint32_t id, uint32_t iid, void **out); // 0x7db96a: hands out `iid` of the window's list box `id`

    // 0x744d24 (__thiscall on the table): a text reference "table,entry,group", the last in hex; false without the key.
    static bool GetTextReference(const cTSUIPropertyTable &properties, const char *key, uint16_t *table, uint16_t *entry,
                                 uint32_t *group);

    static constexpr uint32_t kBlack = vacation_ui::ListColors::kBlack;

    cRZAutoRefCount<cITSWinListBox> mList;               // +0x0c
    cRZAutoRefCount<cIGZUnknown> mFont;                  // +0x10
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarContainer; // +0x14
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarArrows;   // +0x18
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarThumb;    // +0x1c
    vacation_ui::ListColors mColors;                     // +0x20
    uint32_t mHighlightedRowColor = kBlack;              // +0x34
    uint32_t mNormalRowColor = kBlack;                   // +0x38
    uint32_t mDisabledRowColor = kBlack;                 // +0x3c
    // DEVIATION(init): 0x7db721 leaves +0x40 as the block had it; OnGenMessage5 writes it before anything reads it.
    uint32_t mRowHeight = 0;                             // +0x40
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;            // +0x44
    cRZAutoRefCount<cIGZWinTextEdit> mDescription;       // +0x48
    cRZAutoRefCount<cIGZWinBitmap> mPicture;             // +0x4c
    cRZAutoRefCount<cIGZLegacyImage> mDefaultImage;      // +0x50: for a neighbourhood without a picture
    cRZAutoRefCount<cITSNeighborhoodInfo> mSelected;     // +0x54
    cTSUIPropertyTable mProperties;                      // +0x58

private:
    void LoadStyle();
    void ShowSelected();
    void FillList(cITSNeighborhoodInfo *parent, uint32_t kind, int32_t category);
    // Loads the dialog's script and becomes the procedure of its window. `controls` owns the window: its last release tears
    // the window down, so the caller keeps both as long as the dialog is used.
    bool LoadWindow(uint32_t scriptInstance, cRZAutoRefCount<cIGZScriptableControlSet> &controls,
                    cRZAutoRefCount<cIGZWinProcHost> &host);
};

static_assert(sizeof(cTSWinProcSubNeighborhoodPreview) == cTSWinProcSubNeighborhoodPreview::kSize, "size");
static_assert(offsetof(cTSWinProcSubNeighborhoodPreview, mList) == 0x0c &&
                  offsetof(cTSWinProcSubNeighborhoodPreview, mColors) == 0x20 &&
                  offsetof(cTSWinProcSubNeighborhoodPreview, mHighlightedRowColor) == 0x34 &&
                  offsetof(cTSWinProcSubNeighborhoodPreview, mRowHeight) == 0x40 &&
                  offsetof(cTSWinProcSubNeighborhoodPreview, mWindow) == 0x44 &&
                  offsetof(cTSWinProcSubNeighborhoodPreview, mSelected) == 0x54 &&
                  offsetof(cTSWinProcSubNeighborhoodPreview, mProperties) == 0x58,
              "layout");

extern "C" const uint8_t cTSWinProcSubNeighborhoodPreview_Constructor; // 0x7db721
extern "C" const uint8_t cTSWinProcSubNeighborhoodPreview_Destructor;  // 0x7db7a5

extern "C" const OwnedVTable ts2_cTSWinProcSubNeighborhoodPreview_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSubNeighborhoodPreview_face_vftable;
inline const void *cTSWinProcSubNeighborhoodPreview::OwnVTable()
{
    return &ts2_cTSWinProcSubNeighborhoodPreview_vftable;
}
inline const void *cTSWinProcSubNeighborhoodPreview::OwnFaceVTable()
{
    return &ts2_cTSWinProcSubNeighborhoodPreview_face_vftable;
}

struct cTSWinProcSubNeighborhoodPreviewAdapters {
    using Self = cTSWinProcSubNeighborhoodPreview;
    using Face = cITSWinProcSubNeighborhoodPreview;
    using Window = ifaces::cIGZWin;
    static bool __fastcall DoWinProcMessage(Self *self, void *, Window *window, WindowMessage *message);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, Window *window, WindowMessage *message);
    static cITSNeighborhoodInfo *__fastcall Choose(Face *face, void *, cITSNeighborhoodInfo *parent, uint32_t kind,
                                                   int32_t category);
    static void __fastcall CommitDescription(Self *self);
    static bool __fastcall SetUpListBox(Self *self, void *, uint32_t id, uint32_t iid, void **out);
    static bool __fastcall GetTextReference(const cTSUIPropertyTable *properties, void *, const char *key, uint16_t *table,
                                            uint16_t *entry, uint32_t *group);
};
