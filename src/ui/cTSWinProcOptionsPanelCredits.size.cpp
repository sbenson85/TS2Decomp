#include "ui/cTSWinProcOptionsPanelCredits.h"

#include "app/AppInit.h"
#include "audio/cTSAudioEvent.h"
#include "audio/cTSAudioMusicManager.h"
#include "audio/cTSAudioSoundManager.h"
#include "gz/cGZWinHTML.h"
#include "gz/cIGZCOM.h"
#include "ifaces/cIGZWin.h"
#include "misc/UtilitiesC.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "ts/cTSString.h"

#include <bit>
#include <cctype>
#include <cstdlib>

#pragma comment(linker, "/alternatename:_cTSWinProcOptionsPanelCredits_Constructor=??0cTSWinProcOptionsPanelCredits@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcOptionsPanelCredits_Destructor=??1cTSWinProcOptionsPanelCredits@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanelCredits_vftable=??_7cTSWinProcOptionsPanelCredits@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanelCredits_face_vftable=??_7cTSWinProcOptionsPanelCredits@@6BcITSWinProcOptionsSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanelCredits_msg_vftable=??_7cTSWinProcOptionsPanelCredits@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanelCredits_credits_vftable=??_7cTSWinProcOptionsPanelCredits@@6B@")

cTSWinProcOptionsPanelCredits::cTSWinProcOptionsPanelCredits()
{
    mPauseTimer.Construct(kStopwatchModeMs);
    mScrollTimer.Construct(kStopwatchModeMs);
}

cTSWinProcOptionsPanelCredits::~cTSWinProcOptionsPanelCredits() noexcept = default;

cITSWinProcOptionsPanelCredits *__cdecl cTSWinProcOptionsPanelCredits::Create()
{
    auto *obj = new cTSWinProcOptionsPanelCredits();
    return obj ? static_cast<cITSWinProcOptionsPanelCredits *>(obj) : nullptr;
}

bool cTSWinProcOptionsPanelCredits::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSWinProcOptionsPanelCredits::kIID) {
        *ppv = static_cast<cITSWinProcOptionsPanelCredits *>(this);
        AddRef();
        return true;
    }
    return cTSWinProcOptionsSubPanel::QueryInterface(riid, ppv);
}

bool cTSWinProcOptionsPanelCredits::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == kMsgScrollbarValueChanged) {
        mHtmlView->SetScrollPos(0, static_cast<int32_t>(message->param3));
        return true;
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcOptionsPanelCredits::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    StartCreditsMusic();

    mPanelWindow = window;
    mPanelWindow->SetFlag(kWinFlagTick, 1);

    auto *container = static_cast<ifaces::cIGZWin *>(window->GetChildWindowFromIDRecursive(kChildHtmlContainer));
    if (container != nullptr) {
        cRZAutoRefCount<cIGZWWWSystem> wwwSystem;
        if (!GZCOM()->GetClassObject(cIGZWWWSystem::kCLSID, cIGZWWWSystem::kIID, wwwSystem.AsPPVoid())) {
            wwwSystem = static_cast<cIGZWWWSystem *>(new cGZWWWSystem);
        }
        if (wwwSystem.Get() != nullptr) {
            wwwSystem->Init();
            cRZString directory;
            appinit::GetAppOptionText(kOptionProxyServer, directory.AsInterface(), 1, 0, -1);
            wwwSystem->SetDirectory(&directory);
            wwwSystem->SetUseCache(false);
            wwwSystem->SetUseCookies(false);
            wwwSystem->Start();
        }

        mHtmlView = static_cast<cIGZWinHTML *>(new cGZWinHTML);
        mHtmlView->ClearPageFlag(cIGZWinHTML::kFillsBackground);
        mHtmlView->ClearPageFlag(cIGZWinHTML::kUnidentified2);
        mHtmlView->ClearPageFlag(cIGZWinHTML::kHorizontalScrollbar);
        mHtmlView->ClearPageFlag(cIGZWinHTML::kVerticalScrollbar);
        mHtmlView->ClearPageFlag(cIGZWinHTML::kKeysScroll);
        mHtmlView->ClearPageFlag(cIGZWinHTML::kFollowsLinks);
        mHtmlView->ClearPageFlag(cIGZWinHTML::kOutline);

        cRZString htmlPrefix("<html><body><table border=0>");
        cRZString htmlSuffix("</table></body></html>");
        cRZString htmlBody;
        cRZString baseCredits;

        htmlBody.Append(*htmlPrefix.AsInterface());

        for (int32_t bit = static_cast<int32_t>(appinit::HighestOptionBit()); bit > 0; --bit) {
            if ((appinit::IsOptionSet(static_cast<uint32_t>(bit)) & 0xffu) != 0u) {
                const uint32_t tableId = static_cast<uint32_t>(bit + 0x1000) & 0xffffu;
                cTSString header;
                header.Construct(tableId, 1, kExpansionCreditsGroup, kStringTableResourceType);
                if (header.mString.Strlen() != 0) {
                    AppendFormattedCreditsLine(&htmlBody, &header.mString, kExpansionCreditsGroup, tableId);
                }
                header.Destruct();
            }
        }

        uint32_t entry = 1;
        for (;;) {
            cTSString chunk;
            chunk.Construct(1, entry, kBaseCreditsGroup, kStringTableResourceType);
            if (chunk.mString.Strlen() == 0) {
                chunk.Destruct();
                break;
            }
            baseCredits.mString.append(chunk.mString.mString);
            chunk.Destruct();
            ++entry;
        }

        AppendFormattedCreditsLine(&htmlBody, &baseCredits, kBaseCreditsGroup, 2);
        htmlBody.Append(*htmlSuffix.AsInterface());

        mHtmlView->SetWWWSystem(wwwSystem.Get());
        {
            cRZString noFixedFace;
            cRZString fontFace("ITC Benguiat Gothic");
            mHtmlView->SetFonts(fontFace, noFixedFace);
        }
        {
            cRZString emptyBase;
            mHtmlView->LoadHTML(&htmlBody.mString, &emptyBase);
        }
        mHtmlView->SetMargins(2, 2, 2, 2);

        ifaces::cIGZWin *htmlWin = mHtmlView->GetWindow();
        htmlWin->SetAreaRect(container->GetAreaPtr());
        static_cast<ifaces::cIGZWin *>(container->GetParent())->InsertChild(htmlWin);

        window->GetChildInterfaceRecursive(kChildScrollbar, cIGZWinScrollbar2::kIID, mScrollbar.AsPPVoid());
        if (mScrollbar.Get() != nullptr) {
            int32_t contentSize[2] = {0, 0};
            mHtmlView->GetContentSize(contentSize);
            mScrollbar->SetMaxValue(contentSize[1], true);
            mScrollbar->SetVisibleRange(mHtmlView->GetWindow()->GetHeight(), true);
        }
    }

    mScrollPos = 0;
    mPauseTimer.Restart();
    mPauseTimer.Elapsed();
    mScrollTimer.Stop();
    return cTSWinProcOptionsSubPanel::OnGenMessage5(window, message);
}

bool cTSWinProcOptionsPanelCredits::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    StopCreditsMusic();
    mPauseTimer.Stop();
    mScrollTimer.Stop();

    if (mHtmlView.Get() != nullptr) {
        ifaces::cIGZWin *htmlWin = mHtmlView->GetWindow();
        static_cast<ifaces::cIGZWin *>(htmlWin->GetParent())->DestroyWindow(htmlWin);
        mHtmlView = nullptr;
    }
    mScrollbar = nullptr;
    mPanelWindow = nullptr;
    return cTSWinProcOptionsSubPanel::OnGenMessage6(window, message);
}

bool cTSWinProcOptionsPanelCredits::OnTick(ifaces::cIGZWin *)
{
    int32_t scrollX = 0;
    int32_t scrollY = 0;
    mHtmlView->GetScrollPos(&scrollX, &scrollY);

    if (scrollY != mScrollPos) {
        if (mScrollTimer.IsRunning()) {
            mScrollTimer.Stop();
            mPauseTimer.mStart = 0;
            mPauseTimer.mAccumulated = 0;
            mPauseTimer.Start();
        }
        if (mScrollbar.Get() != nullptr) {
            mScrollbar->SetValue(scrollY, false);
        }
    }

    if (mScrollTimer.IsRunning()) {
        const uint32_t elapsed = mScrollTimer.Elapsed();
        const int32_t newPos = static_cast<int32_t>((elapsed * kScrollSpeedPxPerSec) / 1000u);
        mScrollPos = newPos;
        mHtmlView->SetScrollPos(0, newPos);
        if (mScrollbar.Get() != nullptr) {
            mScrollbar->SetValue(newPos, false);
        }
    } else {
        mScrollPos = scrollY;
        const int32_t resumedMs = (scrollY * 1000) / static_cast<int32_t>(kScrollSpeedPxPerSec);
        mScrollTimer.SetCount(static_cast<int64_t>(resumedMs));
        mScrollTimer.Stop();
    }

    if (mPauseTimer.IsRunning() && mPauseTimer.Elapsed() > kPauseBeforeAutoScrollMs) {
        mPauseTimer.Stop();
        mScrollTimer.Start();
    }
    return true;
}

void cTSWinProcOptionsPanelCredits::StartCreditsMusic()
{
    if (mMusicPlaying) return;

    ScopedRef musicRef;
    AcquireAudioMusicManager(&musicRef);
    ServiceQueryHolder soundRef;
    soundRef.QueryWithIdsB();

    auto *musicMgr = static_cast<cITSAudioMusicManager *>(musicRef.mObject);
    auto *soundMgr = static_cast<cITSAudioSoundManager *>(soundRef.mObject);
    if (musicMgr != nullptr && soundMgr != nullptr) {
        musicMgr->Pause(0.0f);

        const uint32_t keyLow = StringKeyParser::Crc24("credits_lp", false) | 0xff000000u;
        const uint32_t keyHigh = StringKeyParser::Crc32("credits_lp", true);

        cRZAutoRefCount<cITSAudioEvent> event;
        GZCOM()->GetClassObject(0xcbc79579, cITSAudioEvent::kIid, event.AsPPVoid());
        if (event.Get() != nullptr) {
            event->SetUint32(kAudioParamTrack, keyLow);
            event->SetUint32(kAudioParamCategory, keyHigh);
            event->SetUint32(kAudioParamFadeInMs, 500);
            event->SetUint32(kAudioParamFadeOutMs, 1000);
            event->SetUint32(kAudioParamLoop, 1);
            soundMgr->Request22(keyLow, keyHigh, std::bit_cast<uint32_t>(this), event.Get());
            soundMgr->Request26(std::bit_cast<uint32_t>(this), 0, 4, 0);
            mMusicPlaying = true;
        }
    }

    soundRef.ReleaseObject();
    musicRef.ReleaseObject();
}

void cTSWinProcOptionsPanelCredits::StopCreditsMusic()
{
    if (!mMusicPlaying) return;
    mMusicPlaying = false;

    ScopedRef musicRef;
    AcquireAudioMusicManager(&musicRef);
    ServiceQueryHolder soundRef;
    soundRef.QueryWithIdsB();

    auto *musicMgr = static_cast<cITSAudioMusicManager *>(musicRef.mObject);
    auto *soundMgr = static_cast<cITSAudioSoundManager *>(soundRef.mObject);
    if (musicMgr != nullptr && soundMgr != nullptr) {
        soundMgr->Request27(std::bit_cast<uint32_t>(this), 0);
        musicMgr->Resume(0.0f);
    }

    soundRef.ReleaseObject();
    musicRef.ReleaseObject();
}

void cTSWinProcOptionsPanelCredits::SetShown(bool shown)
{
    if (shown) {
        StartCreditsMusic();
    } else {
        StopCreditsMusic();
    }
    cTSWinProcOptionsSubPanel::SetShown(shown);
}

void cTSWinProcOptionsPanelCredits::AppendFormattedCreditsLine(cRZString *out, const cRZString *line, uint32_t group,
                                                               uint32_t table)
{
    const char *p = line->ToChar();
    const char *const end = p + line->Strlen();
    while (p != end) {
        const char ch = *p++;
        if (ch == '$') {
            char digits[32];
            uint32_t count = 0;
            while (std::isdigit(static_cast<unsigned char>(*p)) != 0 && count < 31) {
                digits[count++] = *p++;
            }
            digits[count] = '\0';
            if (static_cast<int32_t>(count) > 0) {
                const long index = std::strtol(digits, nullptr, 0);
                cTSString expanded;
                expanded.Construct(table, static_cast<uint32_t>(index + 1), group, kStringTableResourceType);
                out->Append(*expanded.AsInterface());
                expanded.Destruct();
            }
        } else {
            out->Append(&ch, 1);
        }
    }
}

using Adapters = cTSWinProcOptionsPanelCreditsAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}

bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}

cTSWinProcOptionsPanelCredits *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcOptionsPanelCredits::~cTSWinProcOptionsPanelCredits();
    if ((flags & 1) != 0) ::operator delete(self, sizeof(cTSWinProcOptionsPanelCredits));
    return self;
}

bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}

bool __fastcall Adapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}

bool __fastcall Adapters::OnTick(Self *self, void *, ifaces::cIGZWin *window)
{
    return self->Self::OnTick(window);
}

void __fastcall Adapters::StartCreditsMusic(Self *self)
{
    self->Self::StartCreditsMusic();
}

void __fastcall Adapters::StopCreditsMusic(Self *self)
{
    self->Self::StopCreditsMusic();
}

void __fastcall Adapters::SetShown(cITSWinProcOptionsSubPanel *face, void *, bool shown)
{
    static_cast<Self *>(face)->Self::SetShown(shown);
}

void __fastcall Adapters::AppendFormattedCreditsLine(Self *self, void *, cRZString *out, const cRZString *line,
                                                     uint32_t group, uint32_t table)
{
    self->AppendFormattedCreditsLine(out, line, group, table);
}
