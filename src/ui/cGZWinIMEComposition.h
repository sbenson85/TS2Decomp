#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "gz/cGZWinIMEServerW32.h" // cGZIMEComposition
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cGZWinTextEdit.h"

class cIGZFont;
class cIGZString;
class cIGZWinTextEdit;

// cIGZWinIMEComposition (iid 0x2ac44a90, class 0x2ac45170; 34 slots, vtable 0xe5a474): the IME composition
// window interface. Slots 6, 7, 10..24 mirror the corresponding cIGZWinTextEdit slots; slots 8/9 and 25..29
// are distinct from cIGZWinTextEdit's GetColor/SetColor and flag methods (so face +0x100 keeps cGZWinTextEdit's
// slots unchanged).
class cIGZWinIMEComposition : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x2ac44a90;
    static constexpr uint32_t kClassId = 0x2ac45170;

    virtual void *GetWindow() = 0;                                                       // 3 (folded 0x3a4f40: this + 8)
    virtual bool Activate() = 0;                                                         // 4 (0x96d71f)
    virtual bool Teardown() = 0;                                                         // 5 (0x96ea9a)
    virtual cIGZFont *GetFontObject() = 0;                                               // 6 (thunk 0x96d2c7 -> 0x2309ea)
    virtual void SetFontObject(cIGZUnknown *font) = 0;                                   // 7 (thunk 0x96e1a6 -> 0x95160c)
    virtual bool GetCompositionColor(int32_t index, uint32_t *native) = 0;               // 8 (0x96d2a0)
    virtual bool SetCompositionColor(int32_t index, uint32_t color) = 0;                 // 9 (0x96dfa7)
    virtual bool GetCaretColor(uint32_t *native) = 0;                                    // 10 (thunk 0x96d26d -> 0x94f12d)
    virtual void SetCaretColor(uint32_t color) = 0;                                      // 11 (0x96de8f)
    virtual bool GetCaretPeriod(uint32_t *period) = 0;                                   // 12 (thunk 0x96d283 -> 0x94f14e)
    virtual bool SetCaretPeriod(uint32_t period) = 0;                                    // 13 (thunk 0x96dead -> 0x95140d)
    virtual uint32_t GetOutlineColor(uint8_t *outlined, uint32_t *native) = 0;           // 14 (thunk 0x96d2dd -> 0x94f84f)
    virtual void SetOutlineColor(bool outlined, uint32_t color) = 0;                     // 15 (thunk 0x96e1bc -> 0x9517db)
    virtual int32_t GetGutterX() = 0;                                                    // 16 (0x96d339)
    virtual void SetGutterX(int32_t x) = 0;                                              // 17 (thunk 0x96e1d2 -> 0x95229c)
    virtual int32_t GetGutterY() = 0;                                                    // 18 (0x96d34b)
    virtual void SetGutterY(int32_t y) = 0;                                              // 19 (thunk 0x96e1e8 -> 0x9522e6)
    virtual void Autofit() = 0;                                                          // 20 (thunk 0x96dd16 -> 0x950ebc)
    virtual void GetTextBuffer(char *outBuf, uint32_t *ioLen) = 0;                       // 21 (thunk 0x96d30d -> 0x94fa47)
    virtual void GetText(cIGZString &out) = 0;                                           // 22 (thunk 0x96d302 -> 0x1c1c61)
    virtual const char *GetInitialValue() = 0;                                           // 23 (0x96d2f3)
    virtual uint32_t GetTextLength() = 0;                                                // 24 (folded 0x2309ea)
    virtual void SetIMEFlagBits(uint32_t mask) = 0;                                      // 25 (0x96df34)
    virtual void SetIMEFlags(uint32_t flags) = 0;                                        // 26 (0x96df58)
    virtual void ClearIMEFlagBits(uint32_t mask) = 0;                                    // 27 (0x96ce71)
    virtual bool IsIMEFlagSet(uint32_t mask) = 0;                                        // 28 (0x96da33)
    virtual uint32_t GetIMEFlags() = 0;                                                  // 29 (0x96d299)
    virtual void UpdatePosition() = 0;                                                   // 30 (0x96e4a6)
    virtual void UpdateColors() = 0;                                                     // 31 (0x96e1fe)
    virtual void UpdateComposition(const cGZIMEComposition *composition) = 0;            // 32 (0x96dfd9)
    virtual void UpdateCursor(const cGZIMEComposition *composition) = 0;                 // 33 (0x96decd)
};

// cGZWinTextEdit embeds cRZStopwatch, which is #pragma pack(4) in our tree but 8-byte aligned in the original
// binary; this aligned base restores cGZWinTextEdit's 8-byte alignment so it sits at +8 (+4..+7 padding) and
// sizeof(cGZWinIMEComposition) rounds to 0x368 without adding data members or touching cGZWinTextEdit.h.
class alignas(8) cGZWinTextEditAligned : public cGZWinTextEdit {
protected:
    using cGZWinTextEdit::cGZWinTextEdit;
};

// cGZWinIMEComposition (RVAs 1.18.0.187): the floating IME composition window built by cGZWinIMEProxy.
//
// Faces (RTTI order): +0 cIGZWinIMEComposition (vtable 0xe5a474, 34 slots), +8 cGZWinTextEdit (vtable 0xe5a500,
// 178 slots; 8-byte aligned from cGZWinTextEdit's cRZStopwatch), +0x100 cIGZWinTextEdit (vtable 0xe5a7cc, 100
// slots). Size 0x368 (deleting destructor 0x96cd38 frees 0x368).
class cGZWinIMEComposition : public cIGZWinIMEComposition, public cGZWinTextEditAligned {
public:
    static constexpr uint32_t kSize = 0x368;
    static constexpr uint32_t kWindowId = 0xac57ece;
    static constexpr uint32_t kLangKorean = 0x14;
    static constexpr uint32_t kColorCount = 8;
    static constexpr uint32_t kUnderlineColorCount = 4;
    static constexpr uint32_t kMsgKeyEvent = 4;

    cGZWinIMEComposition();                    // 0x96ca20
    ~cGZWinIMEComposition() noexcept override; // 0x96cbcb (deleting: +8 slot 170, 0x96cd38)
    cGZWinIMEComposition(const cGZWinIMEComposition &) = delete;
    cGZWinIMEComposition &operator=(const cGZWinIMEComposition &) = delete;

    // 0x92f691 (COM class 0x2ac45170 factory): new, construct, returns the +0 face.
    static cIGZWinIMEComposition *__cdecl Create();

    // cIGZUnknown shared across all three faces (compiler emits +8 and +0x100 adjustor thunks).
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x96dbb2
    uint32_t AddRef() override { return cGZWin::AddRef(); }  // 1 (thunk -> cGZWin::AddRef)
    uint32_t Release() override { return cGZWin::Release(); } // 2 (thunk -> cGZWin::Release)

    // cGZWinTextEdit / cGZWin overrides (+8 face).
    bool DoMessage(cGZMessage *message) override; // +8 slot 3, 0x96cee9
    bool Activate() override;                     // +0 slot 4 / +8 slot 4 / +0x100 slot 3, 0x96d71f
    bool Teardown() override;                     // +0 slot 5 / +8 slot 5 / +0x100 slot 4, 0x96ea9a
    bool Draw() override;                         // +8 slot 101, 0x96d054

    // cIGZWinIMEComposition (+0) and matching cIGZWinTextEdit (+0x100) slots.
    void *GetWindow() override { return static_cast<cGZWin *>(this); }               // +0 slot 3 / +0x100 slot 5 (0x3a4f40)
    cIGZFont *GetFontObject() override { return cGZWinTextEdit::GetFontObject(); }   // +0 slot 6 / +0x100 slot 8
    void SetFontObject(cIGZUnknown *font) override { cGZWinTextEdit::SetFontObject(font); } // +0 slot 7 / +0x100 slot 9
    bool GetCompositionColor(int32_t index, uint32_t *native) override;              // +0 slot 8, 0x96d2a0
    bool SetCompositionColor(int32_t index, uint32_t color) override;                // +0 slot 9, 0x96dfa7
    bool GetCaretColor(uint32_t *native) override { return cGZWinTextEdit::GetCaretColor(native); } // +0 slot 10 / +0x100 slot 19
    void SetCaretColor(uint32_t color) override;                                     // +0 slot 11 / +0x100 slot 18, 0x96de8f
    bool GetCaretPeriod(uint32_t *period) override { return cGZWinTextEdit::GetCaretPeriod(period); } // +0 slot 12 / +0x100 slot 79
    bool SetCaretPeriod(uint32_t period) override { return cGZWinTextEdit::SetCaretPeriod(period); }  // +0 slot 13 / +0x100 slot 78
    uint32_t GetOutlineColor(uint8_t *outlined, uint32_t *native) override           // +0 slot 14 / +0x100 slot 40
    {
        return cGZWinTextEdit::GetOutlineColor(outlined, native);
    }
    void SetOutlineColor(bool outlined, uint32_t color) override                     // +0 slot 15 / +0x100 slot 39
    {
        cGZWinTextEdit::SetOutlineColor(outlined, color);
    }
    int32_t GetGutterX() override { return mGutterX; }                               // +0 slot 16 / +0x100 slot 41, 0x96d339
    void SetGutterX(int32_t x) override { cGZWinTextEdit::SetGutterX(x); }           // +0 slot 17 / +0x100 slot 42
    int32_t GetGutterY() override { return mGutterY; }                               // +0 slot 18 / +0x100 slot 43, 0x96d34b
    void SetGutterY(int32_t y) override { cGZWinTextEdit::SetGutterY(y); }           // +0 slot 19 / +0x100 slot 44
    void Autofit() override { cGZWinTextEdit::Autofit(); }                           // +0 slot 20 / +0x100 slot 45
    void GetTextBuffer(char *outBuf, uint32_t *ioLen) override { cGZWinTextEdit::GetTextBuffer(outBuf, ioLen); } // +0 slot 21 / +0x100 slot 46
    void GetText(cIGZString &out) override { cGZWinTextEdit::GetText(out); }         // +0 slot 22 / +0x100 slot 47
    const char *GetInitialValue() override { return mText.Data(); }                  // +0 slot 23 / +0x100 slot 48, 0x96d2f3
    uint32_t GetTextLength() override { return mText.Strlen(); }                     // +0 slot 24 / +0x100 slot 49 (0x2309ea)
    void SetIMEFlagBits(uint32_t mask) override;                                     // +0 slot 25, 0x96df34
    void SetIMEFlags(uint32_t flags) override;                                       // +0 slot 26, 0x96df58
    void ClearIMEFlagBits(uint32_t mask) override;                                   // +0 slot 27, 0x96ce71
    bool IsIMEFlagSet(uint32_t mask) override;                                       // +0 slot 28, 0x96da33
    uint32_t GetIMEFlags() override { return mIMEFlags; }                            // +0 slot 29, 0x96d299
    void UpdatePosition() override;                                                  // +0 slot 30, 0x96e4a6
    void UpdateColors() override;                                                    // +0 slot 31, 0x96e1fe
    void UpdateComposition(const cGZIMEComposition *composition) override;           // +0 slot 32, 0x96dfd9
    void UpdateCursor(const cGZIMEComposition *composition) override;                // +0 slot 33, 0x96decd

    uint32_t mIMEFlags;                                  // +0x318
    uint32_t mCompositionColors[kColorCount];            // +0x31c..+0x33b
    cRZAutoRefCount<cIGZUnknown> mFocusWindow;           // +0x33c
    cRZAutoRefCount<cIGZWinTextEdit> mFocusTextEdit;     // +0x340
    uint32_t mLanguage;                                  // +0x344
    std::vector<uint8_t> mAttributes;                    // +0x348..+0x353
    uint32_t mUnderlineColors[kUnderlineColorCount];     // +0x354..+0x363
};

static_assert(sizeof(cGZWinIMEComposition) == cGZWinIMEComposition::kSize, "cGZWinIMEComposition size");
static_assert(offsetof(cGZWinIMEComposition, mIMEFlags) == 0x318, "cGZWinIMEComposition layout");
static_assert(offsetof(cGZWinIMEComposition, mCompositionColors) == 0x31c, "cGZWinIMEComposition layout");
static_assert(offsetof(cGZWinIMEComposition, mFocusWindow) == 0x33c, "cGZWinIMEComposition layout");
static_assert(offsetof(cGZWinIMEComposition, mFocusTextEdit) == 0x340, "cGZWinIMEComposition layout");
static_assert(offsetof(cGZWinIMEComposition, mLanguage) == 0x344, "cGZWinIMEComposition layout");
static_assert(offsetof(cGZWinIMEComposition, mAttributes) == 0x348, "cGZWinIMEComposition layout");
static_assert(offsetof(cGZWinIMEComposition, mUnderlineColors) == 0x354, "cGZWinIMEComposition layout");
