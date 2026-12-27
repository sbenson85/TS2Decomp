#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/cIGZWin.h"
#include "rz/cRZWinProc4.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIThumbnailService.h"

#include <cstddef>
#include <cstdint>

class cITSObject;
class cITSProduct;

// 0x6cb047 (__cdecl): what the dialog asks for the object: with `business` the price of an object that is for sale there
// (data word 0x6a) or the object's own value; else its catalogue price, or its own value when no product sells it.
int32_t __cdecl GetObjectPrice(cITSObject *item, bool business);

// The catalogue's product for the object, or null.
cITSProduct *FindCatalogProduct(cITSObject *item);

// cITSWinProcObjectThumbnail (iid 0x6cb38dfd, 14 slots): the +8 face, by which the dialog fills a cell.
class cITSWinProcObjectThumbnail : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x6cb38dfd;

    // The columns of the cell's background picture.
    enum Frame : uint32_t { kDisabledFrame = 0, kPlainFrame = 1, kFrameCount = 4 };

    virtual void SetObjectId(int32_t id) = 0;                         // slot 3: 0 empties the cell
    virtual int32_t GetObjectId() = 0;                                // slot 4
    virtual void SetIndex(uint32_t index) = 0;                        // slot 5: of the item in the dialog's list
    virtual uint32_t GetIndex() = 0;                                  // slot 6
    virtual void SetSelected(bool selected) = 0;                      // slot 7
    virtual bool IsSelected() = 0;                                    // slot 8
    virtual void SetEnabled(bool enabled) = 0;                        // slot 9
    virtual void SetFrame(uint32_t frame) = 0;                        // slot 10
    virtual void SetPriceOptions(bool showsPrice, bool business) = 0; // slot 11
    virtual void Refresh() = 0;                                       // slot 12: the picture and the tooltip
    virtual ifaces::cIGZWin *GetWindow() = 0;                         // slot 13
};

// cTSWinProcObjectThumbnail (0x30 bytes; RVAs 1.18.0.187): one cell of cTSWinProcSelectItemsDialog: a toggle button with
// the picture of an object, whose tooltip is the object's name and, if asked for, its price.
//   +0x00 cRZWinProc4 (vtable 0xded174, 25 slots)
//   +0x08 cITSWinProcObjectThumbnail (0xded1dc, 14 slots)
//
// A real class. Only the dialog's CreateCell makes one, so nothing of the game's own tables is reached.
class cTSWinProcObjectThumbnail : public cRZWinProc4, public cITSWinProcObjectThumbnail {
public:
    static constexpr uint32_t kSize = 0x30;
    static constexpr uint32_t kOriginalVTable = 0xded174;
    static constexpr uint32_t kOriginalFaceVTable = 0xded1dc;

    static constexpr uint32_t kCommandButton = 0x287259f6;
    static constexpr uint32_t kCommandToggled = 0x0cb38ba4; // to the parent: the object's id, and 1 when it is selected

    enum Control : uint32_t { kBackground = 1, kPicture = 2, kButton = 3 };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcObjectThumbnail();                    // 0x6caadf
    ~cTSWinProcObjectThumbnail() noexcept override; // 0x6cac3b (deleting: slot 5, 0x6cadb1)
    cTSWinProcObjectThumbnail(const cTSWinProcObjectThumbnail &) = delete;
    cTSWinProcObjectThumbnail &operator=(const cTSWinProcObjectThumbnail &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6cb254
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6cbee3: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x6cc449: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x6cc21e

    // cITSWinProcObjectThumbnail
    void SetObjectId(int32_t id) override;                          // slot 3, 0x6cb677
    int32_t GetObjectId() override { return mObjectId; }            // slot 4, folded
    void SetIndex(uint32_t index) override { mIndex = index; }      // slot 5, folded
    uint32_t GetIndex() override { return mIndex; }                 // slot 6, folded
    void SetSelected(bool selected) override;                       // slot 7, 0x6cb773
    bool IsSelected() override;                                     // slot 8, 0x6cb189
    void SetEnabled(bool enabled) override;                         // slot 9, 0x6cb62b
    void SetFrame(uint32_t frame) override;                         // slot 10, 0x6cb58e
    void SetPriceOptions(bool showsPrice, bool business) override;  // slot 11, 0x6cb7b0
    void Refresh() override;                                        // slot 12, 0x6cb311
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); } // slot 13, folded 0x147a30

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;                      // +0x0c
    cRZAutoRefCount<cITSUIThumbnailService> mThumbnails;           // +0x10
    cRZAutoRefCount<ifaces::GscObjectDefTable> mObjectDefinitions; // +0x14: only Refresh asks whether it is there
    cRZAutoRefCount<cIGZWinBitmap> mPicture;                       // +0x18
    cRZAutoRefCount<cIGZWinBitmap> mBackground;                    // +0x1c
    cRZAutoRefCount<cIGZWinBtn> mButton;                           // +0x20
    bool mShowsPrice = false;                                      // +0x24
    bool mBusinessPrice = false;                                   // +0x25
    int32_t mObjectId = 0;                                         // +0x28
    uint32_t mIndex = 0;                                           // +0x2c

private:
    void UpdateTooltip(cITSObject *object);
    void UpdatePicture(cITSObject *object);
};

static_assert(sizeof(cTSWinProcObjectThumbnail) == cTSWinProcObjectThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcObjectThumbnail, mWindow) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcObjectThumbnail, mPicture) == 0x18, "layout");
static_assert(offsetof(cTSWinProcObjectThumbnail, mShowsPrice) == 0x24, "layout");
static_assert(offsetof(cTSWinProcObjectThumbnail, mObjectId) == 0x28, "layout");
static_assert(offsetof(cTSWinProcObjectThumbnail, mIndex) == 0x2c, "layout");

extern "C" const uint8_t cTSWinProcObjectThumbnail_Constructor; // 0x6caadf
extern "C" const uint8_t cTSWinProcObjectThumbnail_Destructor;  // 0x6cac3b
extern "C" const OwnedVTable ts2_cTSWinProcObjectThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcObjectThumbnail_face_vftable;
inline const void *cTSWinProcObjectThumbnail::OwnVTable() { return &ts2_cTSWinProcObjectThumbnail_vftable; }
inline const void *cTSWinProcObjectThumbnail::OwnFaceVTable() { return &ts2_cTSWinProcObjectThumbnail_face_vftable; }

// The game's slot RVAs (src/hook/tables/cTSWinProcSelectItemsDialog.cpp): `this`, or for the face's slots the face, in ecx.
struct cTSWinProcObjectThumbnailAdapters {
    using Self = cTSWinProcObjectThumbnail;
    using Face = cITSWinProcObjectThumbnail;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall SetObjectId(Face *face, void *, int32_t id);
    static void __fastcall SetSelected(Face *face, void *, bool selected);
    static bool __fastcall IsSelected(Face *face);
    static void __fastcall SetEnabled(Face *face, void *, bool enabled);
    static void __fastcall SetFrame(Face *face, void *, uint32_t frame);
    static void __fastcall SetPriceOptions(Face *face, void *, bool showsPrice, bool business);
    static void __fastcall Refresh(Face *face);
};
