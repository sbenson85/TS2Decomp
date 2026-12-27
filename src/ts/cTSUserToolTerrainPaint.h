#pragma once
// The tool that paints the terrain, and takes paint off it. RVAs are 1.18.0.187.
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "ts/c2DArray.h"
#include "ts/cITSProductPatternTerrain.h"
#include "ts/cTSUserToolGroundCursor.h"
#include "ts/cTSUserToolTerrainBrush.h"
#include "ts/cTSUserToolUndoableTerrainPaint.h"
#include "world/SnapState.h"
#include "world/cWorldDB.h"

#include <cstddef>
#include <cstdint>

class cIGZTimerService;

// From the paint brush's ini file (LoadBrushParameters).
TS2_OWNED_STATIC(float, 1026f78);    // how strong the brush is
TS2_OWNED_STATIC(uint32_t, 1026f7c); // milliseconds between two stamps

// cTSUserToolTerrainPaint (vtables 0xde9830, the brush's 8 slots, and 0xde9854 at +0x64, the tool's 63; 0x16c bytes). While
// the button is down the brush is stamped at the cursor, on one undo record. The terrain's paint has several vertices to a
// tile.
class cTSUserToolTerrainPaint : public cTSUserToolTerrainBrush, public cTSUserToolGroundCursor {
public:
    static constexpr uint32_t kClassId = 0x4b85c71b;
    static constexpr uint32_t kVTable = 0xde9830;
    static constexpr uint32_t kToolVTable = 0xde9854;

    // What the tool window sends to slot 11 (the low word).
    enum Command : uint16_t {
        kCommandPaint = 1,
        kCommandRemove = 2,
    };

    cTSUserToolTerrainPaint();                    // 0x68fe53
    ~cTSUserToolTerrainPaint() noexcept override; // 0x68ff5a (deleting 0x690032)

    static cIGZUnknown *__cdecl Create(); // 0x6903b0: the COM director's factory: new, uncounted

    // 0x690e4e (__cdecl): what all paint tools share, once. ReleaseTerrainPaintStatics (ui/PaintToolStatics.h) undoes it.
    static bool __cdecl LoadStatics();
    // 0x690b2f (__cdecl): the strength and the interval, from the ini files the program was started with.
    static void __cdecl LoadBrushParameters();

    // ---- cTSUserToolTerrainBrush ----
    bool AddPaint(int32_t x, int32_t y, Brush *brush) override;    // 5: 0x69087d
    bool RemovePaint(int32_t x, int32_t y, Brush *brush) override; // 6: 0x690a53
    void SetPosition(const Point *point) override;                 // 7: 0x690609

    // ---- cITSUserTool ----
    bool UnidentifiedSlot3(uint32_t message) override;  // 3: 0x690228: a message (cIGZMessage2 *): the size, paint removed
    bool Init(uint32_t argument) override;              // 4: 0x6903f6: a cIGZVariant * that names the paint
    bool Shutdown() override;                           // 5: 0x690dad
    void UnidentifiedSlot11(uint32_t command) override; // 11: 0x690e1b
    void UnidentifiedSlot13() override;                 // 13: 0x690867: on every tick
    bool UnidentifiedSlot14() override { return mPaintRemoved; } // 14: 0x6903ac
    uint32_t UnidentifiedSlot15() override;             // 15: 0x6903f0: the class id

    // ---- cTSUserToolOneButton, cTSUserToolGroundBased ----
    void OnActivateTool() override;                         // 38: 0x690054: hides the grid
    void OnDeactivateTool() override;                       // 49: 0x6901f4
    void UnidentifiedSlot55(GroundCursorPos *pos) override; // 55: 0x690aad: the cursor moves
    void UnidentifiedSlot56(GroundCursorPos *pos) override; // 56: 0x690658: the button goes down
    void UnidentifiedSlot57(void *pos) override;            // 57: 0x6907fe: and up
    void UnidentifiedSlot58(GroundCursorPos *pos) override; // 58: 0x690797: the cursor moves with the button down

    static constexpr uint32_t kBrushSizes = 3;

    bool mInitialized;                                       // +0xcc
    bool mPainting;                                          // +0xcd
    bool mPaintRemoved;                                      // +0xce: the catalogue has just lost the tool's paint
    bool mCanPaint;                                          // +0xcf: false once the family cannot pay
    uint32_t mRemoving;                                      // +0xd0: 0 or 1
    uint32_t mNextTime;                                      // +0xd4: of the next stamp, in the timer's milliseconds
    nTSWorld::TerrainRect mTiles;                            // +0xd8: the lot's, the ends not included
    int32_t mVerticesX, mVerticesY;                          // +0xe8: the lot's paint vertices; nothing reads them
    uint32_t mBrushSize;                                     // +0xf0: 0 to 2
    cRZAutoRefCount<cTSUserToolUndoableTerrainPaint> mRecord; // +0xf4: while the button is down
    uint32_t mPaintVerticesPerTile;                          // +0xf8
    float mVertexStep;                                       // +0xfc: in tiles
    uint8_t mLayer;                                          // +0x100: the terrain's number for the paint
    cRZAutoRefCount<nTSCatalogProducts::cITSProductTerrainPaint> mPaint; // +0x104
    cRZAutoRefCount<nTSWorld::cIWorldDB> mWorld;             // +0x108
    cRZAutoRefCount<nTSWorld::cIWorldTerrain> mTerrain;      // +0x10c
    cRZAutoRefCount<cIGZTimerService> mTimer;                // +0x110
    nTSWorld::c2DArray<uint8_t> mUnidentified114;            // +0x114 UNKNOWN: only 0x68fe53 and 0x68ff5a (made, freed) touch it
    uint32_t mUnidentified130;                               // +0x130 UNKNOWN: 0x68fe53 leaves it as the memory was
    MessageIdSet mMessageIds;                                // +0x134
    GroundCursorPos mLastPos;                                // +0x13c
    ObjectPlacement::SnapState mErrors;                      // +0x148: why the last stamp could not
    bool mErrorReported;                                     // +0x168: mErrors has this stamp's error; one is enough

private:
    // A tool starts with the slots of a message target.
    cIGZMessageTarget2 *MessageTarget()
    {
        return reinterpret_cast<cIGZMessageTarget2 *>(static_cast<cITSUserTool *>(this));
    }
    void ReportError(int32_t code, const nTSWorld::WorldTile *tile); // 0x69007d (ret 8)
    void ResetErrors();                                              // 0x6901dd
    void Paint(const GroundCursorPos *pos);                          // 0x6900dd (ret 4): one stamp
    void UpdateAction();                                             // 0x690d29
    void SetBrushSize(uint32_t size);                                // 0x690d41 (ret 4)
    void UpdateCursorEffect();                                       // 0x690e99
    static uint8_t PaintAmount(const Brush &brush);                  // inlined in 0x69087d and 0x690a53
};
static_assert(offsetof(cTSUserToolTerrainPaint, mInitialized) == 0xcc, "mInitialized offset");
static_assert(offsetof(cTSUserToolTerrainPaint, mTiles) == 0xd8, "mTiles offset");
static_assert(offsetof(cTSUserToolTerrainPaint, mRecord) == 0xf4, "mRecord offset");
static_assert(offsetof(cTSUserToolTerrainPaint, mPaint) == 0x104, "mPaint offset");
static_assert(offsetof(cTSUserToolTerrainPaint, mUnidentified114) == 0x114, "mUnidentified114 offset");
static_assert(offsetof(cTSUserToolTerrainPaint, mMessageIds) == 0x134, "mMessageIds offset");
static_assert(offsetof(cTSUserToolTerrainPaint, mErrors) == 0x148, "mErrors offset");
static_assert(offsetof(cTSUserToolTerrainPaint, mErrorReported) == 0x168, "mErrorReported offset");
static_assert(sizeof(cTSUserToolTerrainPaint) == 0x16c, "cTSUserToolTerrainPaint size");
