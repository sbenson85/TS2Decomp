#pragma once
// cGZWinHTML (0x60c bytes, RVAs 1.18.0.187): the window that shows an HTML page (cHTMLDocument) and scrolls it. It asks the
// WWW system (cGZWWWSystem) for the page, or is given its text, and tells the window that takes its commands what happens
// (the messages in cIGZWinHTML.h). The credits panel shows the credits in one.
//   +0x00 cGZWin              vtable 0xe5ba8c, 173 slots
//   +0xf8 cIGZWinHTML         vtable 0xe5bd44, 35 slots
//   +0xfc cIGZMessageTarget2  vtable 0xe5bdd4, 4 slots: the WWW system's answers
//
//   cGZWinHTML.size.cpp      life, settings, loading a page
//   cGZWinHTMLView.size.cpp  layout, scrolling, drawing, mouse and keys
#include "gz/cGZWin.h"
#include "gz/cHTMLLayout.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZWinHTML.h"
#include "rz/cRZHTTPUrl.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <string>

class cHTMLBODY;
class cHTMLDocument;
class cHTMLElement;
class cIGZGimexFactory;
class cIGZWinScrollbar;
struct cGZWWWOperation;
struct ScopedRef;

class cGZWinHTML : public cGZWin, public cIGZWinHTML, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kVTable = 0xe5ba8c; // the game's three
    static constexpr uint32_t kHTMLVTable = 0xe5bd44;
    static constexpr uint32_t kTargetVTable = 0xe5bdd4;
    static const void *OwnVTable();
    static const void *OwnHTMLVTable();
    static const void *OwnTargetVTable();

    // To itself, posted, for a page's text comes while a message is on its way or from another thread.
    static constexpr uint32_t kPageReadyMessage = 0xedf504f4;
    static constexpr uint32_t kPageFailedMessage = 0xedf504f5; // param1 the transaction's status

    cGZWinHTML();           // 0x978bd1
    ~cGZWinHTML() override; // 0x978d79; deleting slot 170, 0x978e25

    // cIGZUnknown, for the three faces (0x97a398 and 0x97a3a3, 0x5c51e5 and 0x5c51f0, 0x5c6ab7 and 0x5c6ac2 lead to these).
    // cIGZUnknown is the cIGZWinHTML face.
    bool QueryInterface(uint32_t riid, void **out) override;       // slot 0, 0x97a34a
    uint32_t AddRef() override { return cGZWin::AddRef(); }        // slot 1 (folded, 0x15e520)
    uint32_t Release() override { return cGZWin::Release(); }      // slot 2, 0x932619

    // cGZWin
    bool DoMessage(cGZMessage *message) override;                  // slot 3, 0x979100
    bool Activate() override;                                      // slot 4, 0x979e87
    bool Teardown() override;                                      // slot 5, 0x97adcc
    void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) override; // slot 64, 0x97a511
    bool Draw() override;                                          // slot 101, 0x9799ff
    void SetBackgroundColor(uint8_t red, uint8_t green, uint8_t blue) override; // slot 120, 0x97a5f5
    bool OnKeyDown(uint32_t key, uint32_t modifiers) override;     // slot 151, 0x979452
    bool OnMouseDown(int32_t x, int32_t y, uint32_t keys) override; // slot 155, 0x979846
    bool OnMouseUp(int32_t x, int32_t y, uint32_t keys) override;  // slot 157, 0x9798f0
    bool OnMouseMove(int32_t x, int32_t y, uint32_t keys) override; // slot 159, 0x97988c
    bool OnMouseWheel(int32_t x, int32_t y, uint32_t keys, int32_t delta) override; // slot 160, 0x979959
    bool OnTick(uint32_t time) override;                           // slot 164, 0x9799d0: only while the page has a BLINK
    bool OnCommand(uint32_t command, uint32_t windowId) override;  // slot 165, 0x9793a4

    // cIGZWinHTML
    ifaces::cIGZWin *GetWindow() override { return Self(); }       // slot 3 (folded, 0x5b8509)
    bool SetWWWSystem(cIGZWWWSystem *system) override;             // slot 4, 0x97ad92
    State GetState() override { return mState; }                   // slot 5, 0x979dc3
    void GetScrollPos(int32_t *left, int32_t *top) override;       // slot 6, 0x979e46
    void SetScrollPos(int32_t left, int32_t top) override;         // slot 7, 0x97aa93
    bool GetAnchorBounds(const cRZString *name, cGZRect *bounds) override; // slot 8, 0x979cb6
    bool ScrollToAnchor(const cRZString *name) override;           // slot 9, 0x97a453
    void GetContentSize(int32_t *size) override;                   // slot 10, 0x979d1b
    bool SetVerticalScrollbarImage(cIGZLegacyImage *image, const cGZRect *rect) override;   // slot 11, 0x97a819
    bool SetHorizontalScrollbarImage(cIGZLegacyImage *image, const cGZRect *rect) override; // slot 12, 0x97a792
    bool GetVerticalScrollbarImage(cIGZLegacyImage **image, cGZRect *rect) override;        // slot 13, 0x979e1d
    bool GetHorizontalScrollbarImage(cIGZLegacyImage **image, cGZRect *rect) override;      // slot 14, 0x979df4
    bool GetURL(cRZString *url) override;                          // slot 15, 0x979e5d
    bool GetRequestedURL(cRZString *url) override;                 // slot 16, 0x979dca
    bool LoadURL(const cRZURL *url, bool reload) override;         // slot 17, 0x97ab94
    bool Load(const cRZString *url, bool reload) override;         // slot 18, 0x97ad51
    bool SetBaseURL(const cRZString *url) override;                // slot 19, 0x97a58f
    bool LoadAppended(const cRZString *text) override;             // slot 20, 0x97a734
    bool GetSource(std::string *html) override;                    // slot 21, 0x979ce6
    bool LoadHTML(const std::string *html, const cRZString *url) override; // slot 22, 0x97a5cd
    void SetMissingImageName(const cIGZString &name) override;     // slot 23, 0x97a725
    bool Stop() override;                                          // slot 24, 0x978fce
    bool FollowLink(const cIGZString *url) override;               // slot 25, 0x97906b
    void SetPageFlag(uint32_t flag) override;                      // slot 26, 0x97a627
    void SetPageFlags(uint32_t flags) override;                    // slot 27, 0x97a645
    void ClearPageFlag(uint32_t flag) override;                    // slot 28, 0x97904b
    bool HasPageFlag(uint32_t flag) override;                      // slot 29, 0x97a290
    uint32_t GetPageFlags() override { return mPageFlags; }        // slot 30 (folded, 0x254680)
    void GetMargins(int32_t *left, int32_t *top, int32_t *right, int32_t *bottom) override; // slot 31, 0x979d90
    void SetMargins(int32_t left, int32_t top, int32_t right, int32_t bottom) override;     // slot 32, 0x97a65d
    void SetFontSizes(const uint32_t *sizes) override;             // slot 33, 0x97ab4f
    void SetFonts(const cIGZString &proportional, const cIGZString &fixed) override;        // slot 34, 0x97ab6d

    // cIGZMessageTarget2
    bool DoMessage(void *message) override;                        // slot 3, 0x979273

    // 0x97a2a3 (__thiscall): tells the owner that the page's layout is new, or about to be.
    void PostPageLaidOut();
    // 0x97a1c0 (__thiscall, ret 0xc): a page of that text, which is shown at once or when the message about it comes.
    bool LoadDocument(const std::string *html, const cRZString *url, bool now);
    // 0x97a037 (__thiscall): the page that waits takes the place of the one shown. False without one, or when it is no HTML.
    bool ShowWaitingPage();
    // 0x97a3ae (__thiscall): the next draw lays the page out again.
    void InvalidateLayout();
    // 0x97a69e (__thiscall): the page's part of the window after a change of its size or of the margins; whether it changed.
    bool UpdateLayoutArea();
    // 0x97a2da (__thiscall, ret 0xc): what of the page is at a point of the window.
    bool FindElementAt(cHTMLElement **element, int32_t x, int32_t y);

    // The scroll bars. Each pair of arguments says which ones are meant: the vertical, the horizontal.
    bool ChooseScrollbars();                                 // 0x97aefc (__thiscall): makes the ones the page needs; true
    bool CreateScrollbars(bool vertical, bool horizontal);   // 0x978e4a (__thiscall, ret 8): always true
    void RemoveScrollbars(bool vertical, bool horizontal);   // 0x97a3d6 (__thiscall, ret 8)
    void PlaceScrollbars();                                  // 0x97a8a0 (__thiscall)
    void UpdateScrollbars(bool withRange);                   // 0x97a97a (__thiscall, ret 4): the view's place to the bars

private:
    // The original has these inline.
    bool TellOwner(uint32_t id, uint32_t param2, uint32_t param3);
    bool TellOwner(uint32_t id, cRZString *text, uint32_t param3);
    cHTMLBODY *Body(); // of the page shown; null: nothing to see
    void LayOutPage(cHTMLBODY *body);
    void ResetView();
    bool ScrollByKey(uint32_t key, const cGZRect &content);
    void DrawBackground(cHTMLBODY *body);
    void TakePage(const cGZWWWOperation &operation);    // the WWW system has the text
    void TakeFailure(const cGZWWWOperation &operation); // it has none
    void ShowFailure(uint32_t status, uint32_t shownStatus);

public:
    cHTMLLayout mLayout;                        // +0x100 its mView is the part of the page that is seen
    cHTMLDocument *mPage = nullptr;             // +0x16c counted, the one shown
    cHTMLDocument *mWaitingPage = nullptr;      // +0x170 counted; the WWW system's thread may bring it (RZAtomicExchange)
    cRZString *mErrorPage = nullptr;            // +0x174 counted; what the server sent instead of the page, likewise
    uint32_t mUnused178[4] = {};          // +0x178 unused: 0 from the constructor (0x978c1e), never touched again
    cIGZCursor *mLinkCursor = nullptr;          // +0x188 counted
    cIGZCursor *mPageCursor = nullptr;          // +0x18c counted
    cRZString mMissingImageName;                // +0x190
    uint32_t mPageFlags = kUnidentified2 | kVerticalScrollbar | kKeysScroll | kFollowsLinks | kOutline | kFillsBackground; // +0x1b0
    int32_t mMarginLeft = 4;                    // +0x1b4 around the page, in the window
    int32_t mMarginTop = 4;                     // +0x1b8
    int32_t mMarginRight = 22;                  // +0x1bc with room for the scroll bar
    int32_t mMarginBottom = 4;                  // +0x1c0
    // Unused: the constructor's values (0x978c7b to 0x978c91), never read
    uint32_t mUnused1c4[4] = {10, 1, 0, 1}; // +0x1c4
    cIGZWinScrollbar *mVerticalScrollbar = nullptr;   // +0x1d4 counted, null while there is none
    cIGZWinScrollbar *mHorizontalScrollbar = nullptr; // +0x1d8
    cIGZLegacyImage *mVerticalScrollImage = nullptr;   // +0x1dc counted
    cIGZLegacyImage *mHorizontalScrollImage = nullptr; // +0x1e0
    cGZRect mVerticalScrollImageRect = {};      // +0x1e4 empty: the whole image
    cGZRect mHorizontalScrollImageRect = {};    // +0x1f4
    uint32_t mOutlineColor = 0;                 // +0x204 the graphics system's
    cIGZGimexFactory *mImageLoader = nullptr;   // +0x208 counted. The page has its own.
    bool mBlinkPhase = false;                   // +0x20c changes every half second
    uint32_t mFontSizes[kFontSizeCount] = {};   // +0x210
    cRZURL mBaseURL;                            // +0x22c
    cRZURL mURL;                                // +0x358 the page shown
    cRZURL mRequestedURL;                       // +0x484 the last one asked for
    cIGZWWWSystem *mWWWSystem = nullptr;        // +0x5b0 counted
    State mState = kNoPage;                     // +0x5b4
    uint32_t mRequest = 0;                      // +0x5b8 the WWW system's number for it; 0 when it is over
    cRZString mProportionalFace;                // +0x5bc
    cRZString mFixedFace;                       // +0x5dc
    cGZRect mMarkedRect = {};                   // +0x5fc of the page, drawn over; it is only ever empty (0x978d39, 0x97a137)
};
static_assert(sizeof(cGZWinHTML) == 0x60c, "cGZWinHTML: 0x60c bytes (0x978e36)");
static_assert(offsetof(cGZWinHTML, mLayout) == 0x100 && offsetof(cGZWinHTML, mPage) == 0x16c &&
                  offsetof(cGZWinHTML, mErrorPage) == 0x174 && offsetof(cGZWinHTML, mLinkCursor) == 0x188 &&
                  offsetof(cGZWinHTML, mMissingImageName) == 0x190 && offsetof(cGZWinHTML, mPageFlags) == 0x1b0 &&
                  offsetof(cGZWinHTML, mMarginBottom) == 0x1c0 && offsetof(cGZWinHTML, mVerticalScrollbar) == 0x1d4,
              "cGZWinHTML layout");
static_assert(offsetof(cGZWinHTML, mVerticalScrollImageRect) == 0x1e4 && offsetof(cGZWinHTML, mOutlineColor) == 0x204 &&
                  offsetof(cGZWinHTML, mBlinkPhase) == 0x20c && offsetof(cGZWinHTML, mFontSizes) == 0x210 &&
                  offsetof(cGZWinHTML, mBaseURL) == 0x22c && offsetof(cGZWinHTML, mURL) == 0x358 &&
                  offsetof(cGZWinHTML, mRequestedURL) == 0x484 && offsetof(cGZWinHTML, mWWWSystem) == 0x5b0 &&
                  offsetof(cGZWinHTML, mRequest) == 0x5b8 && offsetof(cGZWinHTML, mProportionalFace) == 0x5bc &&
                  offsetof(cGZWinHTML, mFixedFace) == 0x5dc && offsetof(cGZWinHTML, mMarkedRect) == 0x5fc,
              "cGZWinHTML layout");

// 0x978bac (__thiscall on the holder): the framework's WWW system (service cGZWWWSystem::kServiceId), counted; null without
// one. Returns `holder`.
ScopedRef *__fastcall AcquireWWWSystemService(ScopedRef *holder);

extern "C" const uint8_t cGZWinHTML_Constructor; // 0x978bd1
extern "C" const uint8_t cGZWinHTML_Destructor;  // 0x978d79
extern "C" const OwnedVTable ts2_cGZWinHTML_vftable;
extern "C" const OwnedVTable ts2_cGZWinHTML_html_vftable;
extern "C" const OwnedVTable ts2_cGZWinHTML_target_vftable;
inline const void *cGZWinHTML::OwnVTable() { return &ts2_cGZWinHTML_vftable; }
inline const void *cGZWinHTML::OwnHTMLVTable() { return &ts2_cGZWinHTML_html_vftable; }
inline const void *cGZWinHTML::OwnTargetVTable() { return &ts2_cGZWinHTML_target_vftable; }
