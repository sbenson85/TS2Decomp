// cGZWinHTML: life, settings, and how a page comes into the window.
#include "gz/cGZWinHTML.h"

#include "gz/cGZGimexFactory.h"
#include "gz/cGZWWWSystem.h"
#include "gz/cHTMLDocument.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cRZCursor.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/RZAtomicExchange.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinScrollbar.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_cGZWinHTML_Constructor=??0cGZWinHTML@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cGZWinHTML_Destructor=??1cGZWinHTML@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cGZWinHTML_vftable=??_7cGZWinHTML@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinHTML_html_vftable=??_7cGZWinHTML@@6BcIGZWinHTML@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinHTML_target_vftable=??_7cGZWinHTML@@6BcIGZMessageTarget2@@@")

namespace {

constexpr uint32_t kImageLoaderClass = 0xa2ffb5d3; // cGZGimexFactory

// The cursor over a link, when the game has added one of its own (the manager itself makes none with this number).
constexpr uint32_t kGameHandCursor = 0x12;

// mRequest while the WWW system has not said the number yet: the answer may come before the call returns.
constexpr uint32_t kRequesting = 0xffffffff;

template <class T> void ReleaseAndClear(T *&object)
{
    if (!object) return;
    object->Release();
    object = nullptr;
}

void DropPage(cHTMLDocument *page)
{
    page->Shutdown();
    page->Release();
}

} // namespace

// ---- life ----

cGZWinHTML::cGZWinHTML()
{
    cGZWinHTML::SetBackgroundColor(0xff, 0xff, 0xff);
}

// ORIGINAL-BUG: a window that was never activated keeps what it was given (the WWW system, images, pages), for Teardown
// does nothing then (0x97add6).
cGZWinHTML::~cGZWinHTML()
{
    cGZWinHTML::Teardown();
}

bool cGZWinHTML::QueryInterface(uint32_t riid, void **out)
{
    switch (riid) {
    case cRZString::kGZIID_cIGZUnknown:
    case cIGZWinHTML::kIid:
        *out = static_cast<cIGZWinHTML *>(this);
        break;
    case cIGZWin::kIid:
        *out = static_cast<cIGZWin *>(this);
        break;
    case cIGZMessageTarget2::kMessageTarget2Iid:
        *out = static_cast<cIGZMessageTarget2 *>(this);
        break;
    default:
        return cGZWin::QueryInterface(riid, out);
    }
    AddRef();
    return true;
}

ScopedRef *__fastcall AcquireWWWSystemService(ScopedRef *holder)
{
    holder->mObject = nullptr;
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(cGZWWWSystem::kServiceId, cIGZWWWSystem::kIID, &holder->mObject);
    return holder;
}

bool cGZWinHTML::Activate()
{
    if (IsActivated()) return true;
    const bool activated = cGZWin::Activate();

    auto *const cursors = static_cast<cIGZCursorManager *>(GetWinMgr()->GetCursorManager());
    mLinkCursor = cursors->GetCursor(kGameHandCursor);
    if (!mLinkCursor) mLinkCursor = cursors->GetCursor(cRZCursorManager::kHand);
    if (!mLinkCursor) mLinkCursor = cursors->GetCursor(cRZCursorManager::kArrow);
    if (mLinkCursor) mLinkCursor->AddRef();
    mPageCursor = cursors->GetCursor(cRZCursorManager::kArrow);
    if (mPageCursor) mPageCursor->AddRef();

    mMissingImageName.mString = "Missing.jpg";
    if (!mImageLoader) GZCOM()->GetClassObject(kImageLoaderClass, cIGZGimexFactory::kIid, &mImageLoader);
    const cRZString caption("HTML Window");
    SetCaption(&caption);

    if (!mWWWSystem) {
        ScopedRef service;
        AcquireWWWSystemService(&service);
        mWWWSystem = static_cast<cIGZWWWSystem *>(service.mObject); // with the reference it came with
        if (!mWWWSystem) GZCOM()->GetClassObject(cIGZWWWSystem::kCLSID, cIGZWWWSystem::kIID, &mWWWSystem);
    }

    mLayout.mWindow = this;
    mLayout.mBuffer = mTargetBuffer;
    UpdateLayoutArea();
    if (!mURL.mText.IsEmpty() && LoadURL(&mURL, false)) ResetView();
    return activated;
}

bool cGZWinHTML::Teardown()
{
    if (!IsActivated()) return true;
    Stop();
    ReleaseAndClear(mImageLoader);
    ReleaseAndClear(mWWWSystem);
    ReleaseAndClear(mLinkCursor);
    ReleaseAndClear(mPageCursor);
    if (mPage) DropPage(mPage);
    mPage = nullptr;
    if (mWaitingPage) DropPage(mWaitingPage);
    mWaitingPage = nullptr;
    ReleaseAndClear(mErrorPage);
    ReleaseAndClear(mVerticalScrollbar);
    ReleaseAndClear(mHorizontalScrollbar);
    ReleaseAndClear(mVerticalScrollImage);
    ReleaseAndClear(mHorizontalScrollImage);
    return cGZWin::Teardown();
}

// ---- messages ----

bool cGZWinHTML::TellOwner(uint32_t id, uint32_t param2, uint32_t param3)
{
    WindowMessage message{};
    message.id = id;
    message.object = static_cast<cIGZWinHTML *>(this);
    message.param2 = static_cast<int32_t>(param2);
    message.param3 = param3;
    return SendMessageStruct(FocusFallback(), &message);
}

bool cGZWinHTML::TellOwner(uint32_t id, cRZString *text, uint32_t param3)
{
    WindowMessage message{};
    message.id = id;
    message.object = static_cast<cIGZWinHTML *>(this);
    message.object2 = static_cast<cIGZString *>(text);
    message.param3 = param3;
    return SendMessageStruct(FocusFallback(), &message);
}

void cGZWinHTML::PostPageLaidOut()
{
    WindowMessage message{};
    message.id = kPageLaidOutMessage;
    message.object = static_cast<cIGZWinHTML *>(this);
    PostMessageStruct(FocusFallback(), &message);
}

bool cGZWinHTML::DoMessage(cGZMessage *message)
{
    const WindowMessage &windowMessage = *AsWindowMessage(message);
    switch (windowMessage.id) {
    case kPageReadyMessage:
        ShowWaitingPage();
        return true;
    case kPageFailedMessage:
        ShowFailure(static_cast<uint32_t>(windowMessage.param1), windowMessage.param3);
        return true;
    default:
        return cGZWin::DoMessage(message);
    }
}

// The page the server sent instead, else one of our own; neither when the owner deals with it.
void cGZWinHTML::ShowFailure(uint32_t status, uint32_t shownStatus)
{
    cRZString *errorPage = RZAtomicExchange(mErrorPage, nullptr);
    const cRZAutoRefCount<cRZString> url(new cRZString(mRequestedURL.mText));
    if (!TellOwner(kLoadFailedMessage, url.Get(), status)) {
        if (errorPage && !errorPage->IsEmpty()) {
            const std::string html(errorPage->ToChar()); // up to the first zero
            LoadDocument(&html, &mRequestedURL.mText, false);
        } else {
            cRZString html;
            // DEVIATION(prose): 0xe5be00 our wording
            html.Sprintf("This page could not be loaded.  Error code: %d\n\n", shownStatus);
            LoadDocument(&html.mString, &mRequestedURL.mText, false);
        }
    }
    ReleaseAndClear(errorPage);
}

bool cGZWinHTML::DoMessage(void *message)
{
    auto *const answer = static_cast<cIGZMessage2Standard *>(message);
    if (answer->GetType() != cGZWWWSystem::kMessageDone) return false;
    const bool succeeded = answer->GetData2() != 0;
    const cGZWWWOperation &operation = *static_cast<const cGZWWWOperation *>(answer->GetVoid3());
    if (succeeded) {
        TakePage(operation);
    } else {
        TakeFailure(operation);
    }
    return true;
}

void cGZWinHTML::TakePage(const cGZWWWOperation &operation)
{
    if (mState != kLoading) return;
    if (!operation.mData.empty() && !LoadDocument(&operation.mData, &mRequestedURL.mText, false)) return;
    if (mRequest == operation.mId || mRequest == kRequesting) mRequest = 0;
}

void cGZWinHTML::TakeFailure(const cGZWWWOperation &operation)
{
    if (mState == kLoading) {
        mState = mPage ? kPageShown : kNoPage;
        if (mRequest == operation.mId || mRequest == kRequesting) mRequest = 0;
    }

    // DEVIATION(ub-fix): 0x979331 takes every transaction for an HTTP one; a file's request has none, and an FTP transfer has
    // no response.
    uint32_t status = 0;
    if (operation.mKind == cGZWWWOperation::kFTP) {
        status = static_cast<const rzftp::cRZFTPTransfer *>(operation.mTransaction)->mStatus;
    } else if (operation.mTransaction) {
        const auto &transaction = *static_cast<const cRZHTTPTransaction *>(operation.mTransaction);
        status = transaction.mStatus;
        const cRZHTTPMessage *const response = transaction.mResponse;
        if (response && !response->mBody.empty()) {
            cRZString *lastErrorPage = RZAtomicExchange(mErrorPage, new cRZString(response->mBody));
            ReleaseAndClear(lastErrorPage);
        }
    }
    // ORIGINAL-BUG: the status goes into param1, but the page about the failure shows param3: always 0 (0x979388, 0x979219).
    PostWindowMessage(Self(), kPageFailedMessage, status, 0, 0);
}

// ---- loading ----

bool cGZWinHTML::LoadURL(const cRZURL *url, bool reload)
{
    if (!IsActivated() || !mWWWSystem || url->mText.IsEmpty()) return false;
    const bool isShown = url->mText.mString == mURL.mText.mString;
    if (isShown && !reload) return true;
    if (isShown) {
        mRequestedURL = mURL;
    } else {
        mRequestedURL.Resolve(&url->mText, &mBaseURL);
    }

    if (mState == kLoading) {
        if (isShown) return true;
        Stop();
    }
    if (mPage) mPage->DropImages();
    mState = kLoading;
    // ORIGINAL-BUG: says that there was no page before, also when there was one (0x97ac87).
    TellOwner(kStateMessage, kLoading, kNoPage);
    mRequest = kRequesting;
    mRequest = mWWWSystem->Request(&mRequestedURL, this, kDeliverInMemory, 0, !isShown);
    if (mRequest == 0 && mState == kLoading) {
        mState = kNoPage;
        TellOwner(kStateMessage, kNoPage, kLoading);
    }
    return true;
}

bool cGZWinHTML::Load(const cRZString *url, bool reload)
{
    const cRZURL parsed(url);
    return LoadURL(&parsed, reload);
}

bool cGZWinHTML::LoadAppended(const cRZString *text)
{
    const cRZString url(mURL.mText.mString + text->mString);
    return Load(&url, false);
}

bool cGZWinHTML::LoadHTML(const std::string *html, const cRZString *url)
{
    Stop();
    return LoadDocument(html, url, true);
}

bool cGZWinHTML::Stop()
{
    if (mState != kLoading) return true;
    const bool wasRequested = mRequest != 0;
    if (wasRequested) {
        mWWWSystem->Cancel(mRequest);
        mRequest = 0;
    }
    mState = kNoPage;
    TellOwner(kStateMessage, kNoPage, kLoading);
    return wasRequested;
}

bool cGZWinHTML::FollowLink(const cIGZString *url)
{
    const cRZAutoRefCount<cRZString> copy(new cRZString(*url)); // the link may go with the page
    const bool isWanted = TellOwner(kLinkMessage, copy.Get(), 0);
    if (isWanted && (mPageFlags & kFollowsLinks)) Load(copy.Get(), false);
    return isWanted;
}

bool cGZWinHTML::LoadDocument(const std::string *html, const cRZString *url, bool now)
{
    auto *const page = new cHTMLDocument;
    page->AddRef();
    // ORIGINAL-BUG: the proportional face for both; the fixed one (SetFonts) is never used (0x97a1f6).
    page->Init(this, mWWWSystem, *url, mProportionalFace, mProportionalFace);
    const cRZString source(*html);
    page->SetSource(&source);
    if (cHTMLDocument *const lastPage = RZAtomicExchange(mWaitingPage, page)) DropPage(lastPage);

    if (now) return ShowWaitingPage();
    WindowMessage message{};
    message.id = kPageReadyMessage;
    PostMessageStruct(Self(), &message);
    return true;
}

bool cGZWinHTML::ShowWaitingPage()
{
    cHTMLDocument *const page = RZAtomicExchange(mWaitingPage, nullptr);
    if (!page) return false;
    if (!page->Parse()) {
        DropPage(page);
        return false;
    }
    if (mFontSizes[0] != 0) page->SetFontSizes(mFontSizes, kFontSizeCount);
    cGZWin::SetFlag(kFlagTimerWindow, page->HasBlinkingText());
    cRZString baseURL;
    page->GetBaseURL(&baseURL);
    SetBaseURL(&baseURL);
    ResetView();

    if (mPage) DropPage(mPage);
    mPage = page;
    mLayout.mDocument = page;
    mURL = mRequestedURL;
    mMarkedRect = {};
    RemoveScrollbars(true, true);
    if (mState != kPageShown) {
        const State oldState = mState;
        mState = kPageShown;
        TellOwner(kStateMessage, kPageShown, oldState);
    }
    Invalidate();
    PostPageLaidOut();
    return true;
}

// ---- settings ----

bool cGZWinHTML::SetWWWSystem(cIGZWWWSystem *system)
{
    if (system == mWWWSystem) return true;
    if (system) system->AddRef();
    if (mWWWSystem) mWWWSystem->Release();
    mWWWSystem = system;
    return true;
}

bool cGZWinHTML::GetURL(cRZString *url)
{
    url->mString = mURL.mText.mString;
    return !url->mString.empty();
}

bool cGZWinHTML::GetRequestedURL(cRZString *url)
{
    url->mString = mRequestedURL.mText.mString;
    return !url->mString.empty();
}

bool cGZWinHTML::SetBaseURL(const cRZString *url)
{
    mBaseURL = cRZURL(url);
    return true;
}

bool cGZWinHTML::GetSource(std::string *html)
{
    if (!mPage) return false;
    const cRZString &source = *mPage->GetSource();
    html->assign(source.Data(), source.Strlen());
    return true;
}

void cGZWinHTML::SetMissingImageName(const cIGZString &name)
{
    mMissingImageName = name;
}

void cGZWinHTML::SetPageFlag(uint32_t flag)
{
    if (!(mPageFlags & flag)) SetPageFlags(mPageFlags | flag);
}

void cGZWinHTML::SetPageFlags(uint32_t flags)
{
    mPageFlags = flags;
}

void cGZWinHTML::ClearPageFlag(uint32_t flag)
{
    if (mPageFlags & flag) SetPageFlags(mPageFlags & ~flag);
}

bool cGZWinHTML::HasPageFlag(uint32_t flag)
{
    return (mPageFlags & flag) != 0;
}

void cGZWinHTML::SetFontSizes(const uint32_t *sizes)
{
    std::copy_n(sizes, kFontSizeCount, mFontSizes);
}

void cGZWinHTML::SetFonts(const cIGZString &proportional, const cIGZString &fixed)
{
    mProportionalFace = proportional;
    mFixedFace = fixed;
}
