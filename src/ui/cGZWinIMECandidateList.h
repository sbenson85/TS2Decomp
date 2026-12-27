#pragma once
#include <cstddef>
#include <cstdint>

#include "gz/cGZWinIMEServerW32.h" // cGZIMECandidates
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cGZWinGen.h"

class cIGZFont;
class cIGZWin;

// cIGZWinIMECandidateList (iid 0x2ac44a93, class 0x2ac45173; 18 slots, vtable 0xe5a960): the IME candidate
// list window interface. Flag methods are named *IMEFlag* so IsIMEFlagSet (slot 13) does not override
// cGZWin::IsFlagSet (+4 slot 82).
class cIGZWinIMECandidateList : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x2ac44a93;
    static constexpr uint32_t kClassId = 0x2ac45173;

    virtual cIGZWin *GetWindow() = 0;                                             // 3 (folded 0x1c04e0: this + 4)
    virtual bool Activate() = 0;                                                  // 4 (0x96d368)
    virtual bool Teardown() = 0;                                                  // 5 (0x96ea03)
    virtual cIGZFont *GetFontObject() = 0;                                        // 6 (folded 0x96d2c0: +0x16c)
    virtual void SetFontObject(cIGZUnknown *font) = 0;                            // 7 (0x96e188)
    virtual bool GetColor(int32_t index, uint32_t *native) = 0;                   // 8 (0x96d248)
    virtual bool SetColor(int32_t index, uint32_t color) = 0;                     // 9 (0x96de47)
    virtual void SetIMEFlagBits(uint32_t mask) = 0;                               // 10 (0x96de07)
    virtual void SetIMEFlags(uint32_t flags) = 0;                                 // 11 (0x96de22)
    virtual void ClearIMEFlagBits(uint32_t mask) = 0;                             // 12 (0x96ce54)
    virtual bool IsIMEFlagSet(uint32_t mask) = 0;                                 // 13 (0x96da23)
    virtual uint32_t GetIMEFlags() = 0;                                           // 14 (folded 0x94f848: +0x148)
    virtual void OnCandidatesChanged(const cGZIMECandidates *candidates) = 0;     // 15 (folded 0x96de02 -> slot 17)
    virtual void OnSelectionChanged(const cGZIMECandidates *candidates) = 0;      // 16 (folded 0x96de02 -> slot 17)
    virtual void UpdateCandidates(const cGZIMECandidates *candidates) = 0;        // 17 (0x96e6ab)
};

// cGZWinIMECandidateList (RVAs 1.18.0.187): the floating IME candidate list window built by cGZWinIMEProxy.
//
// Faces (RTTI order): +0 cIGZWinIMECandidateList (vtable 0xe5a960, 18 slots), +4 cGZWinGen (vtable 0xe5a9ac,
// 174 slots), +0xfc cIGZWinGen (vtable 0xe5ac68, 32 slots). Size 0x170 (deleting destructor 0x96cd16 frees 0x170).
class cGZWinIMECandidateList : public cIGZWinIMECandidateList, public cGZWinGen {
public:
    static constexpr uint32_t kSize = 0x170;
    static constexpr uint32_t kWindowId = 0xac57ed7;
    static constexpr uint32_t kDefaultFontId = 0x68963c4c;
    static constexpr uint32_t kColorCount = 6;
    static constexpr uint32_t kGridSize = 0x2f0;
    static constexpr uint32_t kGridFlags = 0x19bff;
    static constexpr uint32_t kMsgKeyEvent = 4;
    static constexpr uint32_t kMsgCandidateSelectionChanged = 0x2ac44ef0;

    cGZWinIMECandidateList();                    // 0x96c9c9
    ~cGZWinIMECandidateList() noexcept override; // 0x96cb79 (deleting: +4 slot 170, 0x96cd16)
    cGZWinIMECandidateList(const cGZWinIMECandidateList &) = delete;
    cGZWinIMECandidateList &operator=(const cGZWinIMECandidateList &) = delete;

    // 0x92f678 (COM class 0x2ac45173 factory): new, construct, returns the +0 face.
    static cIGZWinIMECandidateList *__cdecl Create();

    // cIGZUnknown shared across all three faces (compiler emits +4 and +0xfc adjustor thunks).
    bool QueryInterface(uint32_t riid, void **ppv) override;  // 0, 0x96db7d
    uint32_t AddRef() override { return cGZWin::AddRef(); }   // 1 (thunk -> cGZWin::AddRef)
    uint32_t Release() override { return cGZWin::Release(); } // 2 (thunk -> cGZWin::Release)

    // cGZWinGen / cGZWin overrides (+4 face).
    bool DoMessage(cGZMessage *message) override; // +4 slot 3, 0x96ce97
    bool Activate() override;                     // +0 slot 4 / +4 slot 4, 0x96d368
    bool Teardown() override;                     // +0 slot 5 / +4 slot 5, 0x96ea03

    // cIGZWinIMECandidateList (+0) and matching cIGZWinGen (+0xfc) slot 3.
    cIGZWin *GetWindow() override { return static_cast<cGZWin *>(this); } // +0 slot 3 / +0xfc slot 3 (0x1c04e0)
    cIGZFont *GetFontObject() override { return mFont.Get(); }            // +0 slot 6 (0x96d2c0)
    void SetFontObject(cIGZUnknown *font) override;                       // +0 slot 7, 0x96e188
    bool GetColor(int32_t index, uint32_t *native) override;              // +0 slot 8, 0x96d248
    bool SetColor(int32_t index, uint32_t color) override;                // +0 slot 9, 0x96de47
    void SetIMEFlagBits(uint32_t mask) override;                          // +0 slot 10, 0x96de07
    void SetIMEFlags(uint32_t flags) override;                            // +0 slot 11, 0x96de22
    void ClearIMEFlagBits(uint32_t mask) override;                        // +0 slot 12, 0x96ce54
    bool IsIMEFlagSet(uint32_t mask) override;                            // +0 slot 13, 0x96da23
    uint32_t GetIMEFlags() override { return mIMEFlags; }                 // +0 slot 14 (0x94f848)
    void OnCandidatesChanged(const cGZIMECandidates *candidates) override { UpdateCandidates(candidates); } // +0 slot 15 (0x96de02)
    void OnSelectionChanged(const cGZIMECandidates *candidates) override { UpdateCandidates(candidates); }  // +0 slot 16 (0x96de02)
    void UpdateCandidates(const cGZIMECandidates *candidates) override;   // +0 slot 17, 0x96e6ab

    uint32_t mIMEFlags;                        // +0x148
    uint32_t mColors[kColorCount];             // +0x14c..+0x163
    cRZAutoRefCount<cIGZUnknown> mFocusWindow; // +0x164
    cRZAutoRefCount<cIGZUnknown> mGrid;        // +0x168 (cGZWinGrid, cIGZWinGrid face)
    cRZAutoRefCount<cIGZFont> mFont;           // +0x16c
};

static_assert(sizeof(cGZWinIMECandidateList) == cGZWinIMECandidateList::kSize, "cGZWinIMECandidateList size");
static_assert(offsetof(cGZWinIMECandidateList, mIMEFlags) == 0x148, "cGZWinIMECandidateList layout");
static_assert(offsetof(cGZWinIMECandidateList, mColors) == 0x14c, "cGZWinIMECandidateList layout");
static_assert(offsetof(cGZWinIMECandidateList, mFocusWindow) == 0x164, "cGZWinIMECandidateList layout");
static_assert(offsetof(cGZWinIMECandidateList, mGrid) == 0x168, "cGZWinIMECandidateList layout");
static_assert(offsetof(cGZWinIMECandidateList, mFont) == 0x16c, "cGZWinIMECandidateList layout");
