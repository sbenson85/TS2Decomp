#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZRandom.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSNHoodUserToolBase.h"
#include "ts/cTSUserToolUndoable.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cITSNHoodOccupant;
class cITSNHoodOccupantManager;
class cITSNHoodTerrain;
class cITSNeighborhood;
class cITSUserToolUndoManager;

// Sound key globals initialized by StaticInit.cpp (entries 392 and 441; see standalone/owned_statics.cpp).
TS2_OWNED_STATIC(uint32_t, 10de540); // ui_error
TS2_OWNED_STATIC(uint32_t, 10de604); // ui_build_garden_plop

// 16-byte placement validation error entry appended by CanPlaceOccupant (0x6b1d5f) and shown by OnMouseUp (0x6b2464).
struct cTSNHoodPlacementError {
    uint32_t mStringEntry; // STR# 0x89 entry id (1=lot overlap, 2=occupant overlap, 3=needs land, 4=needs water)
    float mWorldPos[3];
};
static_assert(sizeof(cTSNHoodPlacementError) == 0x10, "cTSNHoodPlacementError size");

// cTSUserToolUndoableNHoodObject (vtables 0xdec5cc +0, 0xdec634 +4, 0x84 bytes, clsid 0xed531038):
// undo record for placing, deleting, or moving neighbourhood decoration occupants.
class cTSUserToolUndoableNHoodObject : public cTSUserToolUndoable {
public:
    static constexpr uint32_t kVTable = 0xdec5cc;
    static constexpr uint32_t kMsgVTable = 0xdec634;
    static constexpr uint32_t kClassId = 0xed531038;

    static constexpr uint32_t kActionNone = 0;
    static constexpr uint32_t kActionPlace = 1;
    static constexpr uint32_t kActionDelete = 2;
    static constexpr uint32_t kActionMoveStart = 3;
    static constexpr uint32_t kActionMoveEnd = 4;

    // What was done to an occupant, and what undoing or doing it again takes.
    // DEVIATION(init): the original leaves the positions and rotations as the memory was; every Record* sets what is read.
    struct Change {
        ~Change(); // 0x6bff11

        uint32_t mActionKind = kActionNone;
        ProductRef mProduct;
        cRZAutoRefCount<cITSNHoodOccupant> mOccupant;
        float mStartPos[3] = {};
        float mStartRotation = 0.0f;
        float mEndPos[3] = {}; // where a move ended
        float mEndRotation = 0.0f;
    };

    cTSUserToolUndoableNHoodObject();                    // 0x6bfe4d
    ~cTSUserToolUndoableNHoodObject() noexcept override; // 0x6bfeb5 (deleting 0x6bff56)

    static cIGZUnknown *__cdecl Create(); // 0x6bff98: the COM director's factory: new, uncounted

    uint32_t UndoSelf() override;   // 21: 0x6c02ec
    uint32_t RedoSelf() override;   // 22: 0x6c02ec, the same function
    uint32_t CommitSelf() override; // 23: 0x6c02f4: takes the change back and forgets it

    void CancelMove(cITSNHoodOccupant *occupant);      // 0x6bff78
    void RecordPlace(cITSNHoodOccupant *occupant);     // 0x6bffd3
    void RecordMoveStart(cITSNHoodOccupant *occupant); // 0x6c0099
    void RecordMoveEnd(cITSNHoodOccupant *occupant);   // 0x6c015f
    void RecordDelete(cITSNHoodOccupant *occupant);    // 0x6c0225

    // 0x6c0304: turns the change round and tells the game about the occupant. A move that was only started stays.
    void ReverseChange();
    // The three it chooses from; true when there was something to do.
    bool TakeAway(Change &change); // 0x6c03d6 (ret 4): what was placed; the change is then a deletion
    bool PutBack(Change &change);  // 0x6c051c (ret 4): a new occupant for what was deleted; the change is then a placement
    bool MoveBack(Change &change); // 0x6c0410 (ret 4): the occupant goes where it came from, and that is where it was

    Change mChange;                                             // +0x54
    cRZAutoRefCount<cITSNHoodOccupantManager> mOccupantManager; // +0x80
};
static_assert(offsetof(cTSUserToolUndoableNHoodObject::Change, mOccupant) == 0x08, "mOccupant offset");
static_assert(offsetof(cTSUserToolUndoableNHoodObject::Change, mStartRotation) == 0x18, "mStartRotation offset");
static_assert(offsetof(cTSUserToolUndoableNHoodObject::Change, mEndRotation) == 0x28, "mEndRotation offset");
static_assert(offsetof(cTSUserToolUndoableNHoodObject, mChange) == 0x54, "mChange offset");
static_assert(offsetof(cTSUserToolUndoableNHoodObject, mOccupantManager) == 0x80, "mOccupantManager offset");
static_assert(sizeof(cTSUserToolUndoableNHoodObject) == 0x84, "cTSUserToolUndoableNHoodObject size");

// cTSUserToolPlopNeighborhoodObject (vtable 0xdeb5d4, 38 slots, 0xf0 bytes):
// neighbourhood tool for placing, moving, rotating, and deleting decoration occupants (flora and props).
class cTSUserToolPlopNeighborhoodObject : public cTSNHoodUserToolBase {
public:
    static constexpr uint32_t kVTable = 0xdeb5d4; // 38 slots
    static constexpr uint32_t kClassId = 0x8c6582d2;

    cTSUserToolPlopNeighborhoodObject();           // 0x6b1887
    ~cTSUserToolPlopNeighborhoodObject() override; // 0x6b1920 (deleting dtor slot 16: 0x6b19ee)

    // 0x6b1a95 (__cdecl): COM factory allocating 0xf0 bytes.
    static cTSUserToolPlopNeighborhoodObject *__cdecl Create();

    // Overridden cIGZMessageTarget2 / cITSUserTool / cTSNHoodUserToolBase slots
    bool UnidentifiedSlot3(uint32_t message) override;                     // 3: 0x6b1a10 (DoMessage)
    bool DoMessage(void *message);                                         // 3: 0x6b1a10
    bool Init(uint32_t a1) override;                                       // 4: 0x6b1ad0
    bool Shutdown() override;                                              // 5: 0x6b2ad1
    uint32_t UnidentifiedSlot10(uint32_t a1, uint32_t a2) override;        // 10: 0x6b1f9a
    void UnidentifiedSlot11(uint32_t a1) override;                         // 11: 0x6b2b78
    uint32_t UnidentifiedSlot15() override;                                // 15: 0x6b1aca
    uint32_t OnMouseEventInternal(uint32_t flags, uint32_t eventType,
                                  const int32_t *pos) override;            // 17: 0x6b2145

    // Private helpers (0x6b1c05..0x6b2b94)
    void CreatePreviewFromProduct();                                       // 0x6b1c05
    bool CanPlaceOccupant(std::vector<cTSNHoodPlacementError> *outErrors); // 0x6b1d5f
    void RecordUndoAction(cITSNHoodOccupant *occupant, uint32_t kind);     // 0x6b20ae
    void NotifyOccupantChanged();                                          // 0x6b21a9
    void CommitPlacement();                                                // 0x6b2256
    void OnMouseDown(const float *worldPos);                               // 0x6b22ab
    void OnMouseMove(const int32_t *screenPos, const float *worldPos);     // 0x6b22fd
    void OnMouseUp(const float *worldPos);                                 // 0x6b2464
    void CancelPlacement();                                                // 0x6b25da
    void RestoreMovingOccupant();                                          // 0x6b263c
    void SaveMovingOccupantState();                                        // 0x6b272e
    void SelectProduct(uint32_t guid);                                     // 0x6b27f9
    void UpdatePreviewPosition(const float *worldPos, bool notify);        // 0x6b2826
    void ApplyRotation(float degrees, bool notify);                        // 0x6b29ff
    void UpdatePlacementHighlight();                                       // 0x6b2b94

    bool mInitialized;                          // +0x78 (cleared in ctor; set in Init; cleared in Shutdown)
    bool mDeleteMode;                           // +0x79 (cleared in ctor; slot 11: 1->false, 2->true)
    float mWorldWidth;                          // +0x7c (Init: mHoodWidth * 10.0f)
    float mWorldHeight;                         // +0x80 (Init: mHoodHeight * 10.0f)
    float mRotation;                            // +0x84 (zeroed in ctor; degrees)
    cRZRandom mRandom;                          // +0x88 (seeded 0xffffffff in ctor)
    // UNKNOWN: +0x94..+0x9f, 12 bytes; never read or written in cTSUserToolPlopNeighborhoodObject.
    uint8_t mUnidentified94[0x0c];
    uint32_t mHoodWidth;                        // +0xa0 (Init: neighborhood GetWidth)
    uint32_t mHoodHeight;                       // +0xa4 (Init: neighborhood GetHeight)
    bool mPlacing;                              // +0xa8 (not touched in ctor; cleared in Init)
    bool mRotating;                             // +0xa9 (cleared in ctor and Init)
    bool mMovingExisting;                       // +0xaa (cleared in ctor; set when picking up an existing occupant)
    float mSavedPos[3];                         // +0xac (position saved when starting move)
    float mSavedRotation;                       // +0xb8 (rotation saved when starting move)
    MessageIdSet mMessageIds;                   // +0xbc ({0xdf})
    float mCursorWorldPos[2];                   // +0xc4 (zeroed in Init; updated in UpdatePreviewPosition)
    float mRotateAnchorPos[2];                  // +0xcc (set on mouse down while placing)
    cITSNeighborhood *mPlopNeighborhood;        // +0xd4 (counted; released in dtor, kept across Shutdown)
    cITSNHoodTerrain *mPlopTerrain;             // +0xd8 (counted)
    cITSNHoodOccupantManager *mOccupantManager; // +0xdc (counted)
    // Kept in a union so the destructor releases mProduct right after mOccupant and before mOccupantManager,
    // matching 0x6b1920's destruction order.
    union {
        ProductRef mProduct;                    // +0xe0 (counted)
    };
    cITSNHoodOccupant *mOccupant;               // +0xe4 (counted)
    cITSUserToolUndoManager *mUndoManager;      // +0xe8 (counted)
    cITSUserToolUndoable *mPendingUndo;         // +0xec (counted)
};
static_assert(offsetof(cTSUserToolPlopNeighborhoodObject, mInitialized) == 0x78, "mInitialized offset");
static_assert(offsetof(cTSUserToolPlopNeighborhoodObject, mDeleteMode) == 0x79, "mDeleteMode offset");
static_assert(offsetof(cTSUserToolPlopNeighborhoodObject, mWorldWidth) == 0x7c, "mWorldWidth offset");
static_assert(offsetof(cTSUserToolPlopNeighborhoodObject, mWorldHeight) == 0x80, "mWorldHeight offset");
static_assert(offsetof(cTSUserToolPlopNeighborhoodObject, mRotation) == 0x84, "mRotation offset");
static_assert(offsetof(cTSUserToolPlopNeighborhoodObject, mRandom) == 0x88, "mRandom offset");
static_assert(offsetof(cTSUserToolPlopNeighborhoodObject, mHoodWidth) == 0xa0, "mHoodWidth offset");
static_assert(offsetof(cTSUserToolPlopNeighborhoodObject, mHoodHeight) == 0xa4, "mHoodHeight offset");
static_assert(offsetof(cTSUserToolPlopNeighborhoodObject, mPlacing) == 0xa8, "mPlacing offset");
static_assert(offsetof(cTSUserToolPlopNeighborhoodObject, mRotating) == 0xa9, "mRotating offset");
static_assert(offsetof(cTSUserToolPlopNeighborhoodObject, mMovingExisting) == 0xaa, "mMovingExisting offset");
static_assert(offsetof(cTSUserToolPlopNeighborhoodObject, mSavedPos) == 0xac, "mSavedPos offset");
static_assert(offsetof(cTSUserToolPlopNeighborhoodObject, mSavedRotation) == 0xb8, "mSavedRotation offset");
static_assert(offsetof(cTSUserToolPlopNeighborhoodObject, mMessageIds) == 0xbc, "mMessageIds offset");
static_assert(offsetof(cTSUserToolPlopNeighborhoodObject, mCursorWorldPos) == 0xc4, "mCursorWorldPos offset");
static_assert(offsetof(cTSUserToolPlopNeighborhoodObject, mRotateAnchorPos) == 0xcc, "mRotateAnchorPos offset");
static_assert(offsetof(cTSUserToolPlopNeighborhoodObject, mPlopNeighborhood) == 0xd4, "mPlopNeighborhood offset");
static_assert(offsetof(cTSUserToolPlopNeighborhoodObject, mPlopTerrain) == 0xd8, "mPlopTerrain offset");
static_assert(offsetof(cTSUserToolPlopNeighborhoodObject, mOccupantManager) == 0xdc, "mOccupantManager offset");
static_assert(offsetof(cTSUserToolPlopNeighborhoodObject, mProduct) == 0xe0, "mProduct offset");
static_assert(offsetof(cTSUserToolPlopNeighborhoodObject, mOccupant) == 0xe4, "mOccupant offset");
static_assert(offsetof(cTSUserToolPlopNeighborhoodObject, mUndoManager) == 0xe8, "mUndoManager offset");
static_assert(offsetof(cTSUserToolPlopNeighborhoodObject, mPendingUndo) == 0xec, "mPendingUndo offset");
static_assert(sizeof(cTSUserToolPlopNeighborhoodObject) == 0xf0, "cTSUserToolPlopNeighborhoodObject size");

struct cTSUserToolUndoableNHoodObjectAdapters {
    static void __fastcall CancelMove(cTSUserToolUndoableNHoodObject *self, void *, cITSNHoodOccupant *occupant);
    static void __fastcall RecordPlace(cTSUserToolUndoableNHoodObject *self, void *, cITSNHoodOccupant *occupant);
    static void __fastcall RecordMoveStart(cTSUserToolUndoableNHoodObject *self, void *, cITSNHoodOccupant *occupant);
    static void __fastcall RecordMoveEnd(cTSUserToolUndoableNHoodObject *self, void *, cITSNHoodOccupant *occupant);
    static void __fastcall RecordDelete(cTSUserToolUndoableNHoodObject *self, void *, cITSNHoodOccupant *occupant);
};

struct cTSUserToolPlopNeighborhoodObjectAdapters {
    static cTSUserToolPlopNeighborhoodObject *__fastcall Construct(cTSUserToolPlopNeighborhoodObject *self, void *);
    static void __fastcall Destruct(cTSUserToolPlopNeighborhoodObject *self, void *);
    static cTSUserToolPlopNeighborhoodObject *__fastcall DeletingDestructor(
        cTSUserToolPlopNeighborhoodObject *self, void *, uint32_t flags);
    static bool __fastcall DoMessage(cTSUserToolPlopNeighborhoodObject *self, void *, void *message);
    static bool __fastcall Init(cTSUserToolPlopNeighborhoodObject *self, void *, uint32_t a1);
    static bool __fastcall Shutdown(cTSUserToolPlopNeighborhoodObject *self, void *);
    static uint32_t __fastcall UnidentifiedSlot10(cTSUserToolPlopNeighborhoodObject *self, void *, uint32_t a1,
                                                  uint32_t a2);
    static void __fastcall UnidentifiedSlot11(cTSUserToolPlopNeighborhoodObject *self, void *, uint32_t a1);
    static uint32_t __fastcall UnidentifiedSlot15(cTSUserToolPlopNeighborhoodObject *self, void *);
    static uint32_t __fastcall OnMouseEventInternal(cTSUserToolPlopNeighborhoodObject *self, void *, uint32_t flags,
                                                    uint32_t eventType, const int32_t *pos);
    static void __fastcall CreatePreviewFromProduct(cTSUserToolPlopNeighborhoodObject *self, void *);
    static bool __fastcall CanPlaceOccupant(cTSUserToolPlopNeighborhoodObject *self, void *,
                                            std::vector<cTSNHoodPlacementError> *outErrors);
    static void __fastcall RecordUndoAction(cTSUserToolPlopNeighborhoodObject *self, void *,
                                            cITSNHoodOccupant *occupant, uint32_t kind);
    static void __fastcall NotifyOccupantChanged(cTSUserToolPlopNeighborhoodObject *self, void *);
    static void __fastcall CommitPlacement(cTSUserToolPlopNeighborhoodObject *self, void *);
    static void __fastcall OnMouseDown(cTSUserToolPlopNeighborhoodObject *self, void *, const float *worldPos);
    static void __fastcall OnMouseMove(cTSUserToolPlopNeighborhoodObject *self, void *, const int32_t *screenPos,
                                       const float *worldPos);
    static void __fastcall OnMouseUp(cTSUserToolPlopNeighborhoodObject *self, void *, const float *worldPos);
    static void __fastcall CancelPlacement(cTSUserToolPlopNeighborhoodObject *self, void *);
    static void __fastcall RestoreMovingOccupant(cTSUserToolPlopNeighborhoodObject *self, void *);
    static void __fastcall SaveMovingOccupantState(cTSUserToolPlopNeighborhoodObject *self, void *);
    static void __fastcall SelectProduct(cTSUserToolPlopNeighborhoodObject *self, void *, uint32_t guid);
    static void __fastcall UpdatePreviewPosition(cTSUserToolPlopNeighborhoodObject *self, void *,
                                                 const float *worldPos, bool notify);
    static void __fastcall ApplyRotation(cTSUserToolPlopNeighborhoodObject *self, void *, float degrees, bool notify);
    static void __fastcall UpdatePlacementHighlight(cTSUserToolPlopNeighborhoodObject *self, void *);
};
