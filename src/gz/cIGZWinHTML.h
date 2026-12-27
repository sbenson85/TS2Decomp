#pragma once
// cIGZWinHTML (iid 0x4a11fd4a, 35 slots; RVAs 1.18.0.187): the HTML window (cGZWinHTML) as the code that shows a page in it
// sees it: what to load, how it looks, and where it is scrolled to. The game's vtable is cGZWinHTML's at +0xf8, 0xe5bd44.
#include "gz/cIGZBuffer.h"
#include "gz/cIGZUnknown.h"

#include <cstdint>
#include <string>

class cIGZLegacyImage;
class cIGZString;
class cIGZWWWSystem;
class cRZString;
class cRZURL;
namespace ifaces {
class cIGZWin;
}

class cIGZWinHTML : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4a11fd4a;

    enum State : uint32_t {
        kNoPage = 0,
        kLoading = 1,
        kPageShown = 2,
    };

    // What the window does by itself (slots 26 to 30).
    enum PageFlag : uint32_t {
        // Set by the constructor (0x978c67) and cleared by the credits panel (0x653742), but read by nothing.
        kUnidentified2 = 0x2,
        kHorizontalScrollbar = 0x4,  // there is one when the page is wider than the window
        kVerticalScrollbar = 0x8,
        kKeysScroll = 0x10,          // the arrows, Page Up and Down, Home and End
        kFollowsLinks = 0x20,        // and shows the hand over them
        kOutline = 0x40,             // a line around the window (black)
        kFillsBackground = 0x80,     // else what is behind the window shows, where the page has no image
    };

    static constexpr int32_t kFontSizeCount = 7; // <FONT SIZE=0> to 6

    // The messages to the window that takes this one's commands (its user data); `object` is this interface.
    static constexpr uint32_t kKeyMessage = 0xe4a85d8d;         // param2 the key, param3 the modifiers; true: it is dealt with
    static constexpr uint32_t kStateMessage = 0xe4a85d8f;       // param2 the State, param3 the one before
    static constexpr uint32_t kLinkMessage = 0xe4a85d91;        // object2 the link's URL (cIGZString); true: go there
    static constexpr uint32_t kLoadFailedMessage = 0xe4a85d92;  // object2 the page's URL (cIGZString), param3 why
    static constexpr uint32_t kPageLaidOutMessage = 0xe4a85d93; // the page's size is new, or about to be

    virtual ifaces::cIGZWin *GetWindow() = 0;                                              // slot 3
    virtual bool SetWWWSystem(cIGZWWWSystem *system) = 0;                                  // slot 4: always true
    virtual State GetState() = 0;                                                          // slot 5
    virtual void GetScrollPos(int32_t *left, int32_t *top) = 0;                            // slot 6 (eax-ignored: SetScrollPos and the credits read none)
    virtual void SetScrollPos(int32_t left, int32_t top) = 0;                              // slot 7: no further than the page goes
    // Slots 8 and 9: the place that <A NAME=...> gives a name to. False when the page has none, or is not laid out yet.
    virtual bool GetAnchorBounds(const cRZString *name, cGZRect *bounds) = 0;              // slot 8
    virtual bool ScrollToAnchor(const cRZString *name) = 0;                                // slot 9: as little as shows it
    virtual void GetContentSize(int32_t *size) = 0;                                        // slot 10: width, height; 0, 0 for no page to see
    // Slots 11 to 14: what the scroll bars are drawn with; an empty rectangle is the whole image. Setting: always true.
    virtual bool SetVerticalScrollbarImage(cIGZLegacyImage *image, const cGZRect *rect) = 0;   // slot 11
    virtual bool SetHorizontalScrollbarImage(cIGZLegacyImage *image, const cGZRect *rect) = 0; // slot 12
    virtual bool GetVerticalScrollbarImage(cIGZLegacyImage **image, cGZRect *rect) = 0;    // slot 13: not counted; false: none
    virtual bool GetHorizontalScrollbarImage(cIGZLegacyImage **image, cGZRect *rect) = 0;  // slot 14
    virtual bool GetURL(cRZString *url) = 0;                                               // slot 15: of the page shown; false: none
    virtual bool GetRequestedURL(cRZString *url) = 0;                                      // slot 16: of the last page asked for
    // Slot 17: gets a page; `reload` when it is the one shown too, and not from the cache then. False when the window is not
    // activated, has no WWW system or there is no URL. Slot 18: the same for its text.
    virtual bool LoadURL(const cRZURL *url, bool reload) = 0;                              // slot 17
    virtual bool Load(const cRZString *url, bool reload) = 0;                              // slot 18
    virtual bool SetBaseURL(const cRZString *url) = 0;                                     // slot 19: what links are relative to; true
    virtual bool LoadAppended(const cRZString *text) = 0;                                  // slot 20: the URL shown with `text` after it
    virtual bool GetSource(std::string *html) = 0;                                         // slot 21: false without a page
    virtual bool LoadHTML(const std::string *html, const cRZString *url) = 0;              // slot 22: at once; `url` is where it is from
    virtual void SetMissingImageName(const cIGZString &name) = 0;                          // slot 23
    virtual bool Stop() = 0;                                                               // slot 24: false when there was nothing to cancel
    virtual bool FollowLink(const cIGZString *url) = 0;                                    // slot 25: what the owner answers to kLinkMessage
    virtual void SetPageFlag(uint32_t flag) = 0;                                           // slot 26
    virtual void SetPageFlags(uint32_t flags) = 0;                                         // slot 27: all of them
    virtual void ClearPageFlag(uint32_t flag) = 0;                                         // slot 28
    virtual bool HasPageFlag(uint32_t flag) = 0;                                           // slot 29
    virtual uint32_t GetPageFlags() = 0;                                                   // slot 30
    virtual void GetMargins(int32_t *left, int32_t *top, int32_t *right, int32_t *bottom) = 0; // slot 31 (eax-ignored: nothing calls it)
    virtual void SetMargins(int32_t left, int32_t top, int32_t right, int32_t bottom) = 0; // slot 32
    virtual void SetFontSizes(const uint32_t *sizes) = 0;                                  // slot 33: kFontSizeCount; the first 0: the page's
    virtual void SetFonts(const cIGZString &proportional, const cIGZString &fixed) = 0;    // slot 34: for the next page
};
