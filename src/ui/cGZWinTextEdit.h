#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinScrollbar.h"
#include "ui/cIGZWinTextEdit.h"
#include "gz/cGZWin.h"
#include "gz/cIGZBuffer.h"        // cGZRect
#include "gz/cIGZWinScrollbar2.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZCallbackTimer.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"

class cIGZClipboardManager;
class cIGZFont;

// cGZWinTextEdit: the UI text edit control (single-line, multi-line, word-wrapped, password, undo/redo, clipboard,
// optional internal or external scrollbars), RVAs 1.18.0.187.
//
// Faces (RTTI order): cGZWin at +0 (vtable 0xe56138, 178 slots: cGZWin's 173 plus 5 of its own, slots 173..177),
// cIGZWinTextEdit at +0xf8 (vtable 0xe56404, 100 slots). Size 0x310 (deleting destructor frees 0x310 bytes).
class cGZWinTextEdit : public cGZWin, public cIGZWinTextEdit {
public:
    static constexpr uint32_t kVTable = 0xe56138;         // cGZWin face (+0)
    static constexpr uint32_t kTextEditVTable = 0xe56404; // cIGZWinTextEdit face (+0xf8)
    static constexpr uint32_t kSize = 0x310;
    static constexpr uint32_t kClassID = cIGZWinTextEdit::kClassID;

    static constexpr uint32_t kDefaultFlags = 0x11ff;
    static constexpr uint32_t kDefaultFontId = 0x68963c4c;

    // Edit style bits (mEditStyle; slots 82 / 83 / 84 / 85 / 86 of cIGZWinTextEdit).
    static constexpr uint32_t kStyleEditable = 0x0001;
    static constexpr uint32_t kStyleWordWrap = 0x0002;
    static constexpr uint32_t kStyleHScroll = 0x0004;
    static constexpr uint32_t kStyleVScroll = 0x0008;
    static constexpr uint32_t kStyleOutline = 0x0010;
    static constexpr uint32_t kStyleOpaque = 0x0020;
    static constexpr uint32_t kStyleCaret = 0x0040;
    static constexpr uint32_t kStyleOverwriteToggle = 0x0080;
    static constexpr uint32_t kStyleUndo = 0x0100;
    static constexpr uint32_t kStyleSingleLine = 0x0200;
    static constexpr uint32_t kStyleNotifyReturn = 0x0400;
    static constexpr uint32_t kStyleNotifyChange = 0x0800;
    static constexpr uint32_t kStyleSelectable = 0x1000;
    static constexpr uint32_t kStylePassword = 0x2000;
    static constexpr uint32_t kStyleOverwrite = 0x4000;
    static constexpr uint32_t kStyleNotifyFocusLost = 0x8000;
    static constexpr uint32_t kStyleShowSelectionAlways = 0x10000;
    static constexpr uint32_t kStyleNotifyFocusGained = 0x20000;
    static constexpr uint32_t kStylePromptActive = 0x40000;
    static constexpr uint32_t kCaretStyle = kStyleEditable | kStyleCaret;

    // Window notifications sent via SendWindowMessage.
    static constexpr uint32_t kNotifyKey = 0x9b1552d5;
    static constexpr uint32_t kNotifyMouseDown = 0x9b1552d6;
    static constexpr uint32_t kNotifyMouseDownR = 0x9b1552d7;
    static constexpr uint32_t kNotifyTextChanged = 0x9b1552d8;
    static constexpr uint32_t kNotifyFocusLost = 0x9b1552d9;
    static constexpr uint32_t kNotifyFocusGained = 0x9b1552da;

    // Internal timer messages posted by the callback timers.
    static constexpr uint32_t kMsgCaretBlink = 0x631b56cc;
    static constexpr uint32_t kMsgDragScroll = 0x631b56cd;
    static constexpr uint32_t kMsgScrollbarValue = 0x887113a3;
    static constexpr uint32_t kMsgScrollbar2Value = 0x4b42dcc7;

    static constexpr uint32_t kColorCount = 6;
    static constexpr uint32_t kSoundCount = 4;

    // Caret and selection snapshot stored in UndoEntry (+0x34, 0x14 bytes).
    struct CaretState {
        uint32_t line = 0;
        uint32_t col = 0;
        uint32_t index = 0;
        uint32_t selStart = 0;
        uint32_t selEnd = 0;
    };

    // One entry in mUndoStack / mRedoStack (0x48 bytes; ctor 0x94cb0f, dtor 0x94cd8e).
    struct UndoEntry {
        bool hasInsert = false;   // +0x00
        uint32_t insertIndex = 0; // +0x04
        uint32_t insertLen = 0;   // +0x08
        bool hasDelete = false;   // +0x0c
        uint32_t deleteIndex = 0; // +0x10
        cRZString deletedText;    // +0x14 (0x20 bytes)
        CaretState caret;         // +0x34 (0x14 bytes)

        UndoEntry() = default;
        UndoEntry(const UndoEntry &other)
            : hasInsert(other.hasInsert),
              insertIndex(other.insertIndex),
              insertLen(other.insertLen),
              hasDelete(other.hasDelete),
              deleteIndex(other.deleteIndex),
              deletedText(other.deletedText),
              caret(other.caret)
        {
        }
        UndoEntry &operator=(const UndoEntry &other)
        {
            hasInsert = other.hasInsert;
            insertIndex = other.insertIndex;
            insertLen = other.insertLen;
            hasDelete = other.hasDelete;
            deleteIndex = other.deleteIndex;
            deletedText.mString = other.deletedText.mString;
            caret = other.caret;
            return *this;
        }
    };

    static const void *OwnVTable();
    static const void *OwnTextEditVTable();

    // 0x92f837: COM class 0x231a1c58 factory (returns primary +0 face).
    static cGZWinTextEdit *__cdecl Create();

    // Timer callbacks registered with mCaretTimer / mScrollTimer.
    static void __cdecl CaretTimerCallback(void *param);  // 0x94d3a8
    static void __cdecl ScrollTimerCallback(void *param); // 0x951179

    explicit cGZWinTextEdit(uint32_t flags = kDefaultFlags); // 0x94cb2e
    ~cGZWinTextEdit() noexcept override;                     // 0x94cc21 (deleting: slot 170, 0x94cdb7)
    cGZWinTextEdit(const cGZWinTextEdit &) = delete;
    cGZWinTextEdit &operator=(const cGZWinTextEdit &) = delete;

    // cIGZUnknown, shared by both faces (compiler emits +0xf8 adjustor thunks).
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x95079a (thunk 0x9507c7)
    uint32_t AddRef() override { return cGZWin::AddRef(); }  // 1 (folded 0x15e520; thunk 0x5c51e5)
    uint32_t Release() override { return cGZWin::Release(); } // 2 (0x932619; thunk 0x5c6ab7)

    // cGZWin overrides (+0).
    bool DoMessage(cGZMessage *message) override;                                    // 3, 0x94d524
    bool Activate() override;                                                        // 4, 0x94fd98 (thunk 0x94fec5)
    bool Teardown() override;                                                        // 5, 0x95232f (thunk 0x952415)
    void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) override; // 64, 0x951323 (thunk 0x95136d)
    uint32_t SetFlag(uint32_t mask, uint32_t value) override;                        // 83, 0x9514e0
    void SetVisible(uint32_t visible) override;                                      // 84, 0x952318
    cIGZString *GetCaption() override { return &mText; }                             // 89 (folded 0x142710)
    bool SetCaption(const cIGZString *text) override;                                // 90, 0x9513d7
    bool Draw() override;                                                            // 101, 0x94e7bc
    bool SetBackgroundColorValue(uint32_t color) override;                           // 118, 0x95149c (thunk 0x9514d5)
    void SetNativeBackgroundColor(uint32_t native) override;                         // 119, 0x951479 (thunk 0x9514ca)
    bool OnKeyChar(uint8_t ch) override;                                             // 150, 0x94d795
    bool OnKeyDown(uint32_t key, uint32_t modifiers) override;                       // 151, 0x94d879
    bool OnKeyUp(uint32_t key, uint32_t modifiers) override;                         // 152, 0x94e493
    bool OnFocusGained(ifaces::cIGZWin *previous) override;                          // 153, 0x94e741
    bool OnFocusLost(ifaces::cIGZWin *next) override;                                // 154, 0x94e4b6
    bool OnMouseDown(int32_t x, int32_t y, uint32_t keys) override;                  // 155, 0x94e501
    bool OnMouseDownR(int32_t x, int32_t y, uint32_t keys) override;                 // 156, 0x94e5ef
    bool OnMouseUp(int32_t x, int32_t y, uint32_t keys) override;                    // 157, 0x94e6b0
    bool OnMouseMove(int32_t x, int32_t y, uint32_t keys) override;                  // 159, 0x94e629
    bool OnMouseWheel(int32_t x, int32_t y, uint32_t keys, int32_t delta) override;  // 160, 0x94e6dc

    // cGZWinTextEdit's own virtual slots on the +0 face (slots 173..177).
    virtual void ResetDefaults(uint32_t flags);    // 173, 0x94fed0
    virtual bool ScrollLeft();                     // 174, 0x950f26
    virtual bool ScrollRight();                    // 175, 0x9510cf
    virtual void MoveCaretByUnits(int32_t delta);  // 176, 0x94fb5d
    virtual bool PlaySound(uint32_t soundIndex);   // 177, 0x94f099

    // cIGZWinTextEdit (+0xf8, 100 slots).
    void *GetWindow() override { return static_cast<cGZWin *>(this); }               // 5 (folded 0x5b8509)
    void GetClientRect(cGZRect *out) override;                                       // 7, 0x94fa6c
    cIGZFont *GetFontObject() override { return mFont.Get(); }                       // 8 (folded 0x2309ea)
    void SetFontObject(cIGZUnknown *font) override;                                  // 9, 0x95160c
    bool SetFont(uint32_t font) override;                                            // 10, 0x951693
    bool GetFont(uint32_t *font) override;                                           // 11, 0x94f385
    bool SetColor(uint32_t index, uint32_t color) override;                          // 12, 0x95166a
    bool SetDefaultTextColor(uint32_t color) override;                               // 13, 0x951649
    bool GetColor(uint32_t index, uint32_t *native) override;                        // 14, 0x94f344
    bool SetColorRGB(uint32_t index, uint32_t rgb) override;                         // 15, 0x951465
    bool GetColorRGB(uint32_t index, uint32_t *rgb) override;                        // 16, 0x94f1d0
    bool ResetColor(uint32_t index) override;                                        // 17, 0x94d3f1
    void SetCaretColor(uint32_t color) override;                                     // 18, 0x9513ee
    bool GetCaretColor(uint32_t *native) override;                                   // 19, 0x94f12d
    void SetBackgroundColor(uint32_t color) override { SetNativeBackgroundColor(color); } // 21 (0x9514ca -> 0x951479)
    uint32_t GetHighlightColor() override;                                           // 22, 0x94f39e
    void SetHighlightColor(uint32_t color) override;                                 // 23, 0x9516e0
    void GetBackgroundImage(cIGZLegacyImage **outImage, bool *outNineSlice) override; // 24, 0x94f112
    void SetBackgroundImage(cIGZLegacyImage *image, bool nineSlice) override;        // 25, 0x951378
    bool ScrollUp() override;                                                        // 26, 0x950ff6
    bool ScrollDown() override;                                                      // 27, 0x950fb1
    bool ScrollToTop() override;                                                     // 28, 0x9511ec
    bool ScrollToBottom() override;                                                  // 29, 0x951198
    bool PageUp() override;                                                          // 30, 0x951083
    bool PageDown() override;                                                        // 31, 0x951028
    int32_t GetMaxText() override { return mMaxText; }                               // 32 (folded 0x94f848)
    void SetMaxText(uint32_t count) override;                                        // 33, 0x9517ce
    int32_t GetMaxGlyphs() override { return mMaxGlyphs; }                           // 34 (folded 0x4190b0)
    void SetMaxGlyphs(uint32_t count) override;                                      // 35, 0x9517c1
    int32_t GetTopLine() override { return mTopLine; }                               // 36 (folded 0x418c40)
    uint32_t GetLineCount() override;                                                // 37, 0x94f83e
    int32_t GetLineHeight() override { return mLineHeight; }                         // 38 (folded 0x93d9b2)
    void SetOutlineColor(bool outlined, uint32_t color) override;                    // 39, 0x9517db
    uint32_t GetOutlineColor(uint8_t *outlined, uint32_t *native) override;          // 40, 0x94f84f
    int32_t GetGutterX() override { return mGutterX; }                               // 41 (folded 0x142860)
    void SetGutterX(int32_t x) override;                                             // 42, 0x95229c
    int32_t GetGutterY() override { return mGutterY; }                               // 43 (folded 0x4e5d90)
    void SetGutterY(int32_t y) override;                                             // 44, 0x9522e6
    void Autofit() override;                                                         // 45, 0x950ebc
    void GetTextBuffer(char *outBuf, uint32_t *ioLen) override;                      // 46, 0x94fa47
    void GetText(cIGZString &out) override { out = mText; }                          // 47 (folded 0x1c1c61)
    const char *GetInitialValue() override { return mText.Data(); }                  // 48 (folded 0x1c1c80)
    uint32_t GetTextLength() override { return mText.Strlen(); }                     // 49 (folded 0x148ba0)
    bool SetText(const cIGZString *text, bool notify) override;                      // 50, 0x9520c0
    bool SetTextRaw(const char *text, uint32_t len, bool notify) override;           // 51, 0x9520ed
    uint32_t InsertTextAtPos(const char *text, uint32_t len, uint32_t line, uint32_t col) override; // 52, 0x9502db
    uint32_t InsertText(const char *text, uint32_t len, uint32_t index) override;    // 53, 0x9500d2
    bool DeleteCharAt(uint32_t index, bool singleChar, cIGZString *deleted) override; // 54, 0x950af1
    uint32_t DeleteRangePos(uint32_t line1, uint32_t col1, uint32_t line2, uint32_t col2,
                            cIGZString *deleted) override;                           // 55, 0x950cfe
    uint32_t DeleteAtPos(uint32_t line, uint32_t col, uint32_t count, cIGZString *deleted) override; // 56, 0x950d55
    uint32_t DeleteRange(uint32_t index, uint32_t count, cIGZString *deleted) override; // 57, 0x950d88
    uint32_t FindText(const char *needle, uint32_t needleLen, uint32_t startPos, bool forward) override; // 58, 0x94d75b
    bool HasPrompt() override;                                                       // 59, 0x94fa9e
    bool GetPrompt(cRZString *text) override;                                        // 60, 0x94f9b9
    void SetPrompt(const cRZString *text, int32_t showNow) override;                 // 61, 0x951810
    void ShowPrompt() override;                                                      // 62, 0x950e5f
    void PointToIndex(uint32_t *outIndex, int32_t x, int32_t y) override;            // 63, 0x94f5a3
    void XToLineCol(uint32_t line, uint32_t *outCol, int32_t x) override;            // 64, 0x94f1e6
    void PointToLineCol(uint32_t *outLine, uint32_t *outCol, int32_t x, int32_t y) override; // 65, 0x94f69a
    void LineColToPoint(uint32_t line, uint32_t col, int32_t *outX, int32_t *outY) override; // 66, 0x94f91b
    void IndexToLineCol(uint32_t *outLine, uint32_t *outCol, uint32_t index) override; // 67, 0x94f60e
    bool LineColToIndex(uint32_t line, uint32_t col, uint32_t *outIndex) override;   // 68, 0x94f55a
    uint32_t GetLineLength(uint32_t line) override;                                  // 69, 0x94f19f
    bool SetInsertMode(bool insert) override;                                        // 70, 0x9516ff
    bool GetInsertMode() override;                                                   // 71, 0x94f5de
    bool SetInsertIndex(uint32_t index) override;                                    // 72, 0x95171f
    bool GetInsertIndex(uint32_t *index) override                                    // 73 (folded 0x94f5e9)
    {
        *index = mCaretIndex;
        return true;
    }
    bool SetInsertPos(int32_t line, int32_t col) override;                           // 74, 0x95175b
    bool GetInsertPos(int32_t *line, int32_t *col) override;                         // 75, 0x94f5f7
    void MoveInsertByChars(int32_t delta) override;                                  // 76, 0x94fab0
    void MoveInsertByWords(int32_t delta) override;                                  // 77, 0x94fc5f
    bool SetCaretPeriod(uint32_t period) override;                                   // 78, 0x95140d
    bool GetCaretPeriod(uint32_t *period) override;                                  // 79, 0x94f14e
    bool GetSelection(uint32_t *outStart, uint32_t *outEnd) override;                // 80, 0x94fa30
    bool SetSelection(uint32_t start, uint32_t end) override;                        // 81, 0x95205b
    void SetFlagBits(uint32_t mask) override;                                        // 82, 0x95151c
    void SetFlags(uint32_t flags) override;                                          // 83, 0x951537
    void ClearFlagBits(uint32_t mask) override;                                      // 84, 0x94d3d7
    bool IsEditFlagSet(uint32_t mask) override;                                      // 85, 0x9504ec
    uint32_t GetFlags() override { return mEditStyle; }                              // 86 (folded 0x254bb0)
    void SetMaxUndo(uint32_t count) override;                                        // 87, 0x9517b4
    int32_t GetMaxUndo() override { return static_cast<int32_t>(mMaxUndo); }         // 88 (folded 0x255140)
    bool Undo() override;                                                            // 89, 0x9525aa
    bool Redo() override;                                                            // 90, 0x95089f
    bool GetVScrollImage(cIGZLegacyImage **image, int32_t *rect) override;           // 91, 0x94fa09
    bool GetHScrollImage(cIGZLegacyImage **image, int32_t *rect) override;           // 92, 0x94f9e2
    bool SetVScrollImage(cIGZLegacyImage *image, const int32_t *rect) override;      // 93, 0x9519bb
    bool SetHScrollImage(cIGZLegacyImage *image, const int32_t *rect) override;      // 94, 0x95193f
    bool SetExternalVScrollbar(cIGZWinScrollbar2 *scrollbar) override;               // 95, 0x951f53
    bool SetExternalHScrollbar(cIGZWinScrollbar2 *scrollbar) override;               // 96, 0x951837
    bool IsVScrollbarVisible() override;                                             // 97, 0x950530
    bool IsHScrollbarVisible() override;                                             // 98, 0x9504f9
    bool SetSound(uint32_t index, uint32_t soundId) override;                        // 99, 0x9520a3

    // Non-virtual internal helpers.
    bool SetCaretBlinking(bool on);                                                  // 0x952420
    void StartDragScrollTimer();                                                     // 0x952476
    void StopDragScrollTimer();                                                      // 0x952495
    void OnCaretBlink();                                                             // 0x952581
    void ShowCaretIfFocused();                                                       // 0x950567
    void StepBackFromNewline();                                                      // 0x950590
    void OnDragScrollTick();                                                         // 0x94d427
    void EnsureFirstLineStart();                                                     // 0x94cdd9
    void SetLineStart(uint32_t lineLen, uint32_t nextLineCount);                     // 0x94d16a
    void ReflowLines(uint32_t startLine);                                            // 0x94d1b5
    int32_t ComputeClientHeight();                                                   // 0x94d306
    int32_t ComputeClientWidth();                                                    // 0x94d357
    void ClampCaretAndSelection();                                                   // 0x94d6ed
    void RecalculateMetrics();                                                       // 0x9507d2
    void EnsureCaretVisible();                                                       // 0x9505ce
    void RefreshVisibilityAndScrollbars();                                           // 0x9526fa
    bool UpdateScrollbarVisibility();                                                // 0x9524b1
    bool CreateScrollbars(bool vertical, bool horizontal);                           // 0x94cdf9
    void DestroyScrollbars(bool vertical, bool horizontal);                          // 0x950c37
    void LayoutScrollbars();                                                         // 0x951a37
    void UpdateScrollbars(bool updateRanges);                                        // 0x951d68
    uint32_t MeasureMaxLineWidth(bool allLines);                                     // 0x94f87f
    uint32_t GetScrollOffsetX();                                                     // 0x94f51f
    void GetVisibleLineSpan(uint32_t line, uint32_t scrollOffsetX, uint32_t *outStart, uint32_t *outEnd,
                            int32_t *outDrawOffsetX);                                // 0x94f3b5
    int32_t FilterControlCharsString(cRZString *text);                               // 0x9509ef
    int32_t FilterControlChars(char *buf, uint32_t *ioLen);                          // 0x950a32
    int32_t FilterThaiSequence(cRZString *inserted, cRZString *existing, uint32_t insertPos); // 0x94d604
    bool InsertTypedString(const cRZString *text);                                   // 0x95030e
    bool RecordUndoInsert(const CaretState *caret, uint32_t pos, const char *inserted, uint32_t insertLen,
                          const char *deleted, uint32_t deleteLen);                  // 0x94d004
    bool RecordUndoDelete(const CaretState *caret, uint32_t pos, const char *deleted, uint32_t deleteLen); // 0x94d0e7
    bool SelectWordAtCaret();                                                        // 0x95122e

    // Re-entrancy guard used by RecalculateMetrics (game static 0x10f4e18, single owner).
    static int32_t sRecalcDepth;

    cRZString mText;                                                // +0x0fc (0x20 bytes)
    cRZString mPasswordMask;                                        // +0x11c (0x20 bytes)
    char mPasswordChar;                                             // +0x13c ('*')
    std::vector<uint32_t> mLineStarts;                              // +0x140 (0x0c bytes)
    uint32_t mCaretLine;                                            // +0x14c
    uint32_t mCaretCol;                                             // +0x150
    uint32_t mCaretIndex;                                           // +0x154
    uint32_t mSelStart;                                             // +0x158
    uint32_t mSelEnd;                                               // +0x15c
    uint32_t mEditStyle;                                            // +0x160 (subobject +0x68)
    int32_t mEncoding;                                              // +0x164 (subobject +0x6c)
    cRZString mPendingLeadBytes;                                    // +0x168 (0x20 bytes)
    cRZString mWordDelimiters;                                      // +0x188 (0x20 bytes)
    cRZString mPromptText;                                          // +0x1a8 (0x20 bytes)
    int32_t mGutterX;                                               // +0x1c8 (subobject +0xd0)
    int32_t mGutterY;                                               // +0x1cc (subobject +0xd4)
    int32_t mClientWidth;                                           // +0x1d0 (subobject +0xd8)
    int32_t mClientHeight;                                          // +0x1d4 (subobject +0xdc)
    int32_t mVisibleLines;                                          // +0x1d8 (subobject +0xe0)
    int32_t mTopLine;                                               // +0x1dc (subobject +0xe4)
    int32_t mTargetCaretX;                                          // +0x1e0 (subobject +0xe8)
    uint32_t mFirstVisibleChar;                                     // +0x1e4 (subobject +0xec)
    int32_t mScrollX;                                               // +0x1e8 (subobject +0xf0)
    cIGZLegacyImage *mBackgroundImage;                              // +0x1ec (subobject +0xf4)
    bool mNineSliceBackground;                                      // +0x1f0 (subobject +0xf8)
    uint32_t mMaxUndo;                                              // +0x1f4 (subobject +0xfc)
    std::vector<UndoEntry> mUndoStack;                              // +0x1f8 (0x0c bytes)
    std::vector<UndoEntry> mRedoStack;                              // +0x204 (0x0c bytes)
    cRZAutoRefCount<cIGZFont> mFont;                                // +0x210 (subobject +0x118)
    uint32_t mFontId;                                               // +0x214 (subobject +0x11c)
    uint32_t mColors[kColorCount];                                  // +0x218..+0x22f (subobject +0x120..+0x137)
    uint32_t mCaretColor;                                           // +0x230 (subobject +0x138)
    uint32_t mHighlightColor;                                       // +0x234 (subobject +0x13c)
    uint32_t mOutlineColor;                                         // +0x238 (subobject +0x140)
    int32_t mLineHeight;                                            // +0x23c (subobject +0x144)
    int32_t mMaxText;                                               // +0x240 (subobject +0x148)
    int32_t mMaxGlyphs;                                             // +0x244 (subobject +0x14c)
    cIGZWinScrollbar *mVScrollbar;                                  // +0x248 (subobject +0x150)
    cIGZWinScrollbar *mHScrollbar;                                  // +0x24c (subobject +0x154)
    cIGZLegacyImage *mVScrollImage;                                 // +0x250 (subobject +0x158)
    cIGZLegacyImage *mHScrollImage;                                 // +0x254 (subobject +0x15c)
    cGZRect mVScrollImageRect;                                      // +0x258 (subobject +0x160)
    cGZRect mHScrollImageRect;                                      // +0x268 (subobject +0x170)
    cRZStopwatch mDoubleClickTimer;                                 // +0x278 (0x18 bytes)
    uint32_t mDoubleClickTime;                                      // +0x290
    uint32_t mCaretBlinkPeriod;                                     // +0x294 (subobject +0x19c)
    bool mCaretVisible;                                             // +0x298
    cRZCallbackTimer mCaretTimer;                                   // +0x29c (0x28 bytes)
    cRZCallbackTimer mScrollTimer;                                  // +0x2c4 (0x28 bytes)
    uint32_t mSoundIds[kSoundCount];                                // +0x2ec..+0x2fb
    cIGZClipboardManager *mClipboard;                               // +0x2fc
    cRZAutoRefCount<cIGZWinScrollbar2> mExternalVScrollbar;         // +0x300 (subobject +0x208)
    cRZAutoRefCount<cIGZWinScrollbar2> mExternalHScrollbar;         // +0x304 (subobject +0x20c)
    cRZAutoRefCount<cIGZWinScrollbar2> mSavedExternalVScrollbar;    // +0x308 (subobject +0x210)
    cRZAutoRefCount<cIGZWinScrollbar2> mSavedExternalHScrollbar;    // +0x30c (subobject +0x214)
};

static_assert(sizeof(cGZWinTextEdit::CaretState) == 0x14, "CaretState size");
static_assert(sizeof(cGZWinTextEdit::UndoEntry) == 0x48, "UndoEntry size");
static_assert(sizeof(cGZWinTextEdit) == cGZWinTextEdit::kSize, "cGZWinTextEdit size");
static_assert(offsetof(cGZWinTextEdit, mText) == 0x0fc, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mPasswordMask) == 0x11c, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mPasswordChar) == 0x13c, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mLineStarts) == 0x140, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mCaretLine) == 0x14c, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mCaretIndex) == 0x154, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mEditStyle) == 0x160, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mEncoding) == 0x164, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mPendingLeadBytes) == 0x168, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mWordDelimiters) == 0x188, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mPromptText) == 0x1a8, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mGutterX) == 0x1c8, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mGutterY) == 0x1cc, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mClientWidth) == 0x1d0, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mTopLine) == 0x1dc, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mBackgroundImage) == 0x1ec, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mNineSliceBackground) == 0x1f0, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mMaxUndo) == 0x1f4, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mUndoStack) == 0x1f8, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mRedoStack) == 0x204, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mFont) == 0x210, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mColors) == 0x218, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mCaretColor) == 0x230, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mHighlightColor) == 0x234, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mOutlineColor) == 0x238, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mLineHeight) == 0x23c, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mMaxText) == 0x240, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mMaxGlyphs) == 0x244, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mVScrollbar) == 0x248, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mHScrollbar) == 0x24c, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mVScrollImage) == 0x250, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mVScrollImageRect) == 0x258, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mDoubleClickTimer) == 0x278, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mDoubleClickTime) == 0x290, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mCaretBlinkPeriod) == 0x294, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mCaretVisible) == 0x298, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mCaretTimer) == 0x29c, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mScrollTimer) == 0x2c4, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mSoundIds) == 0x2ec, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mClipboard) == 0x2fc, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mExternalVScrollbar) == 0x300, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mExternalHScrollbar) == 0x304, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mSavedExternalVScrollbar) == 0x308, "cGZWinTextEdit layout");
static_assert(offsetof(cGZWinTextEdit, mSavedExternalHScrollbar) == 0x30c, "cGZWinTextEdit layout");

extern "C" const uint8_t cGZWinTextEdit_Constructor;

struct cGZWinTextEditAdapters {
    // Constructor / destructor / non-virtual entry points.
    static cGZWinTextEdit *__fastcall Construct(void *memory, void *, uint32_t flags); // 0x94cb2e
    static void __fastcall Destruct(cGZWinTextEdit *self, void *);                     // 0x94cc21
    static bool __fastcall SetCaretBlinking(cGZWinTextEdit *self, void *, uint8_t on); // 0x952420
    static void __fastcall RecalculateMetrics(cGZWinTextEdit *self, void *);           // 0x9507d2

    // Primary-face (+0) virtuals inherited by cGZWinIMEComposition.
    static bool __fastcall QueryInterface(cGZWinTextEdit *self, void *, uint32_t riid, void **ppv);              // 0x95079a
    static bool __fastcall Activate(cGZWinTextEdit *self, void *);                                               // 0x94fd98
    static bool __fastcall Teardown(cGZWinTextEdit *self, void *);                                               // 0x95232f
    static void __fastcall SetArea(cGZWinTextEdit *self, void *, int32_t l, int32_t t, int32_t r, int32_t b);    // 0x951323
    static uint32_t __fastcall SetFlag(cGZWinTextEdit *self, void *, uint32_t mask, uint32_t value);             // 0x9514e0
    static void __fastcall SetVisible(cGZWinTextEdit *self, void *, uint32_t visible);                           // 0x952318
    static bool __fastcall SetCaption(cGZWinTextEdit *self, void *, const cIGZString *text);                     // 0x9513d7
    static bool __fastcall Draw(cGZWinTextEdit *self, void *);                                                   // 0x94e7bc
    static bool __fastcall SetBackgroundColorValue(cGZWinTextEdit *self, void *, uint32_t color);                // 0x95149c
    static void __fastcall SetNativeBackgroundColor(cGZWinTextEdit *self, void *, uint32_t native);              // 0x951479
    static bool __fastcall OnKeyChar(cGZWinTextEdit *self, void *, uint8_t ch);                                  // 0x94d795
    static bool __fastcall OnKeyDown(cGZWinTextEdit *self, void *, uint32_t key, uint32_t modifiers);            // 0x94d879
    static bool __fastcall OnKeyUp(cGZWinTextEdit *self, void *, uint32_t key, uint32_t modifiers);              // 0x94e493
    static bool __fastcall OnFocusGained(cGZWinTextEdit *self, void *, ifaces::cIGZWin *previous);               // 0x94e741
    static bool __fastcall OnFocusLost(cGZWinTextEdit *self, void *, ifaces::cIGZWin *next);                     // 0x94e4b6
    static bool __fastcall OnMouseDown(cGZWinTextEdit *self, void *, int32_t x, int32_t y, uint32_t keys);       // 0x94e501
    static bool __fastcall OnMouseDownR(cGZWinTextEdit *self, void *, int32_t x, int32_t y, uint32_t keys);      // 0x94e5ef
    static bool __fastcall OnMouseUp(cGZWinTextEdit *self, void *, int32_t x, int32_t y, uint32_t keys);         // 0x94e6b0
    static bool __fastcall OnMouseMove(cGZWinTextEdit *self, void *, int32_t x, int32_t y, uint32_t keys);       // 0x94e629
    static bool __fastcall OnMouseWheel(cGZWinTextEdit *self, void *, int32_t x, int32_t y, uint32_t keys,
                                        int32_t delta);                                                          // 0x94e6dc
    static void __fastcall ResetDefaults(cGZWinTextEdit *self, void *, uint32_t flags);                          // 0x94fed0
    static bool __fastcall ScrollLeft(cGZWinTextEdit *self, void *);                                             // 0x950f26
    static bool __fastcall ScrollRight(cGZWinTextEdit *self, void *);                                            // 0x9510cf
    static void __fastcall MoveCaretByUnits(cGZWinTextEdit *self, void *, int32_t delta);                        // 0x94fb5d
    static bool __fastcall PlaySound(cGZWinTextEdit *self, void *, uint32_t soundIndex);                         // 0x94f099

    // cIGZWinTextEdit (+0xf8) face virtuals inherited by cGZWinIMEComposition.
    static void __fastcall GetClientRect(cIGZWinTextEdit *face, void *, cGZRect *out);                           // 0x94fa6c (eax-ignored: out-param scratch pointer)
    static void __fastcall SetFontObject(cIGZWinTextEdit *face, void *, cIGZUnknown *font);                      // 0x95160c
    static bool __fastcall SetFont(cIGZWinTextEdit *face, void *, uint32_t font);                                // 0x951693
    static bool __fastcall GetFont(cIGZWinTextEdit *face, void *, uint32_t *font);                               // 0x94f385
    static bool __fastcall SetColor(cIGZWinTextEdit *face, void *, uint32_t index, uint32_t color);              // 0x95166a
    static bool __fastcall SetDefaultTextColor(cIGZWinTextEdit *face, void *, uint32_t color);                   // 0x951649
    static bool __fastcall GetColor(cIGZWinTextEdit *face, void *, uint32_t index, uint32_t *native);            // 0x94f344
    static bool __fastcall SetColorRGB(cIGZWinTextEdit *face, void *, uint32_t index, uint32_t rgb);             // 0x951465
    static bool __fastcall GetColorRGB(cIGZWinTextEdit *face, void *, uint32_t index, uint32_t *rgb);            // 0x94f1d0
    static bool __fastcall ResetColor(cIGZWinTextEdit *face, void *, uint32_t index);                            // 0x94d3f1
    static bool __fastcall GetCaretColor(cIGZWinTextEdit *face, void *, uint32_t *native);                       // 0x94f12d
    static uint32_t __fastcall GetHighlightColor(cIGZWinTextEdit *face, void *);                                 // 0x94f39e
    static void __fastcall SetHighlightColor(cIGZWinTextEdit *face, void *, uint32_t color);                     // 0x9516e0
    static void __fastcall GetBackgroundImage(cIGZWinTextEdit *face, void *, cIGZLegacyImage **outImage,
                                              bool *outNineSlice);                                               // 0x94f112 (eax-ignored: out-param scratch pointer)
    static void __fastcall SetBackgroundImage(cIGZWinTextEdit *face, void *, cIGZLegacyImage *image,
                                              uint8_t nineSlice);                                                // 0x951378
    static bool __fastcall ScrollUp(cIGZWinTextEdit *face, void *);                                              // 0x950ff6
    static bool __fastcall ScrollDown(cIGZWinTextEdit *face, void *);                                            // 0x950fb1
    static bool __fastcall ScrollToTop(cIGZWinTextEdit *face, void *);                                           // 0x9511ec
    static bool __fastcall ScrollToBottom(cIGZWinTextEdit *face, void *);                                        // 0x951198
    static bool __fastcall PageUp(cIGZWinTextEdit *face, void *);                                                // 0x951083
    static bool __fastcall PageDown(cIGZWinTextEdit *face, void *);                                              // 0x951028
    static void __fastcall SetMaxText(cIGZWinTextEdit *face, void *, uint32_t count);                            // 0x9517ce
    static uint32_t __fastcall GetLineCount(cIGZWinTextEdit *face, void *);                                      // 0x94f83e
    static void __fastcall SetOutlineColor(cIGZWinTextEdit *face, void *, uint8_t outlined, uint32_t color);     // 0x9517db
    static uint32_t __fastcall GetOutlineColor(cIGZWinTextEdit *face, void *, uint8_t *outlined,
                                               uint32_t *native);                                                // 0x94f84f
    static void __fastcall SetGutterX(cIGZWinTextEdit *face, void *, int32_t x);                                 // 0x95229c
    static void __fastcall SetGutterY(cIGZWinTextEdit *face, void *, int32_t y);                                 // 0x9522e6
    static void __fastcall Autofit(cIGZWinTextEdit *face, void *);                                               // 0x950ebc (eax-ignored: void, leftover eax from tail call)
    static void __fastcall GetTextBuffer(cIGZWinTextEdit *face, void *, char *outBuf, uint32_t *ioLen);          // 0x94fa47
    static bool __fastcall SetText(cIGZWinTextEdit *face, void *, const cIGZString *text, uint8_t notify);       // 0x9520c0
    static bool __fastcall SetTextRaw(cIGZWinTextEdit *face, void *, const char *text, uint32_t len,
                                      uint8_t notify);                                                           // 0x9520ed
    static uint32_t __fastcall InsertTextAtPos(cIGZWinTextEdit *face, void *, const char *text, uint32_t len,
                                               uint32_t line, uint32_t col);                                     // 0x9502db
    static uint32_t __fastcall InsertText(cIGZWinTextEdit *face, void *, const char *text, uint32_t len,
                                          uint32_t index);                                                       // 0x9500d2
    static bool __fastcall DeleteCharAt(cIGZWinTextEdit *face, void *, uint32_t index, uint8_t singleChar,
                                        cIGZString *deleted);                                                    // 0x950af1
    static uint32_t __fastcall DeleteRangePos(cIGZWinTextEdit *face, void *, uint32_t line1, uint32_t col1,
                                              uint32_t line2, uint32_t col2, cIGZString *deleted);               // 0x950cfe
    static uint32_t __fastcall DeleteAtPos(cIGZWinTextEdit *face, void *, uint32_t line, uint32_t col,
                                           uint32_t count, cIGZString *deleted);                                 // 0x950d55
    static uint32_t __fastcall DeleteRange(cIGZWinTextEdit *face, void *, uint32_t index, uint32_t count,
                                           cIGZString *deleted);                                                 // 0x950d88
    static uint32_t __fastcall FindText(cIGZWinTextEdit *face, void *, const char *needle, uint32_t needleLen,
                                        uint32_t startPos, uint8_t forward);                                     // 0x94d75b
    static bool __fastcall HasPrompt(cIGZWinTextEdit *face, void *);                                             // 0x94fa9e
    static bool __fastcall GetPrompt(cIGZWinTextEdit *face, void *, cRZString *text);                            // 0x94f9b9
    static void __fastcall SetPrompt(cIGZWinTextEdit *face, void *, const cRZString *text, int32_t showNow);     // 0x951810
    static void __fastcall ShowPrompt(cIGZWinTextEdit *face, void *);                                            // 0x950e5f
    static void __fastcall PointToIndex(cIGZWinTextEdit *face, void *, uint32_t *outIndex, int32_t x,
                                        int32_t y);                                                              // 0x94f5a3 (eax-ignored: out-param scratch pointer)
    static void __fastcall XToLineCol(cIGZWinTextEdit *face, void *, uint32_t line, uint32_t *outCol,
                                      int32_t x);                                                                // 0x94f1e6
    static void __fastcall PointToLineCol(cIGZWinTextEdit *face, void *, uint32_t *outLine, uint32_t *outCol,
                                          int32_t x, int32_t y);                                                 // 0x94f69a
    static void __fastcall LineColToPoint(cIGZWinTextEdit *face, void *, uint32_t line, uint32_t col,
                                          int32_t *outX, int32_t *outY);                                         // 0x94f91b
    static void __fastcall IndexToLineCol(cIGZWinTextEdit *face, void *, uint32_t *outLine, uint32_t *outCol,
                                          uint32_t index);                                                       // 0x94f60e (eax-ignored: out-param scratch pointer)
    static bool __fastcall LineColToIndex(cIGZWinTextEdit *face, void *, uint32_t line, uint32_t col,
                                          uint32_t *outIndex);                                                   // 0x94f55a
    static uint32_t __fastcall GetLineLength(cIGZWinTextEdit *face, void *, uint32_t line);                      // 0x94f19f
    static bool __fastcall SetInsertMode(cIGZWinTextEdit *face, void *, uint8_t insert);                         // 0x9516ff
    static bool __fastcall GetInsertMode(cIGZWinTextEdit *face, void *);                                         // 0x94f5de
    static bool __fastcall SetInsertIndex(cIGZWinTextEdit *face, void *, uint32_t index);                        // 0x95171f
    static bool __fastcall SetInsertPos(cIGZWinTextEdit *face, void *, int32_t line, int32_t col);               // 0x95175b
    static bool __fastcall GetInsertPos(cIGZWinTextEdit *face, void *, int32_t *line, int32_t *col);             // 0x94f5f7
    static void __fastcall MoveInsertByChars(cIGZWinTextEdit *face, void *, int32_t delta);                      // 0x94fab0
    static void __fastcall MoveInsertByWords(cIGZWinTextEdit *face, void *, int32_t delta);                      // 0x94fc5f
    static bool __fastcall SetCaretPeriod(cIGZWinTextEdit *face, void *, uint32_t period);                       // 0x95140d
    static bool __fastcall GetCaretPeriod(cIGZWinTextEdit *face, void *, uint32_t *period);                      // 0x94f14e
    static bool __fastcall GetSelection(cIGZWinTextEdit *face, void *, uint32_t *outStart, uint32_t *outEnd);    // 0x94fa30
    static bool __fastcall SetSelection(cIGZWinTextEdit *face, void *, uint32_t start, uint32_t end);            // 0x95205b
    static void __fastcall SetFlagBits(cIGZWinTextEdit *face, void *, uint32_t mask);                            // 0x95151c
    static void __fastcall SetFlags(cIGZWinTextEdit *face, void *, uint32_t flags);                              // 0x951537
    static void __fastcall ClearFlagBits(cIGZWinTextEdit *face, void *, uint32_t mask);                          // 0x94d3d7
    static bool __fastcall IsEditFlagSet(cIGZWinTextEdit *face, void *, uint32_t mask);                          // 0x9504ec
    static bool __fastcall Undo(cIGZWinTextEdit *face, void *);                                                  // 0x9525aa
    static bool __fastcall Redo(cIGZWinTextEdit *face, void *);                                                  // 0x95089f
    static bool __fastcall GetVScrollImage(cIGZWinTextEdit *face, void *, cIGZLegacyImage **image,
                                           int32_t *rect);                                                       // 0x94fa09
    static bool __fastcall GetHScrollImage(cIGZWinTextEdit *face, void *, cIGZLegacyImage **image,
                                           int32_t *rect);                                                       // 0x94f9e2
    static bool __fastcall SetVScrollImage(cIGZWinTextEdit *face, void *, cIGZLegacyImage *image,
                                           const int32_t *rect);                                                 // 0x9519bb
    static bool __fastcall SetHScrollImage(cIGZWinTextEdit *face, void *, cIGZLegacyImage *image,
                                           const int32_t *rect);                                                 // 0x95193f
    static bool __fastcall SetExternalVScrollbar(cIGZWinTextEdit *face, void *, cIGZWinScrollbar2 *scrollbar);   // 0x951f53
    static bool __fastcall SetExternalHScrollbar(cIGZWinTextEdit *face, void *, cIGZWinScrollbar2 *scrollbar);   // 0x951837
    static bool __fastcall IsVScrollbarVisible(cIGZWinTextEdit *face, void *);                                   // 0x950530
    static bool __fastcall IsHScrollbarVisible(cIGZWinTextEdit *face, void *);                                   // 0x9504f9
    static bool __fastcall SetSound(cIGZWinTextEdit *face, void *, uint32_t index, uint32_t soundId);            // 0x9520a3
};
