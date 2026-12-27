// cTSWinProcTutorialProgressDialog (src/ui/cTSWinProcTutorialProgressDialog.h) and helper 0x935247.
#include "ui/cTSWinProcTutorialProgressDialog.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZLegacyControl.h" // cIGZWinProcHost
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinScrollbar2.h"
#include "gz/cIGZWinText.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h" // ServiceQueryHolder, GetCachedServiceObjectD
#include "rz/MiscHelpersA.h" // ServiceCallWithHeld
#include "rz/MiscHelpersB.h" // GetCachedServiceObjectB
#include "rz/StaticGetters2.h" // GetCachedSingletonB
#include "rz/cRZStringSub.h"
#include "rz/cRZVariant.h"
#include "ts/cTSFamilyRelationshipArray.h" // cRZAutoRefCount
#include "ts/cTSString.h"
#include "gz/cGZWinCtrlMgr.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIPaintingService.h" // ui_image::LoadUIImageResource
#include "ui/cTSWinTextNotification.h" // ui_text::MeasureCharsFittingLines

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcTutorialProgressDialog_vftable=??_7cTSWinProcTutorialProgressDialog@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinProcTutorialProgressDialog_Constructor=??0cTSWinProcTutorialProgressDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcTutorialProgressDialog_Destructor=??1cTSWinProcTutorialProgressDialog@@UAE@XZ")

namespace ui_text {

// 0x935247 (40 bytes, __cdecl)
bool __cdecl SetChildCaption(ifaces::cIGZWin *window, uint32_t childId, const cIGZString *caption)
{
    auto *child = static_cast<ifaces::cIGZWin *>(window->GetChildWindowFromIDRecursive(childId));
    if (!child) return false;
    child->SetCaption(const_cast<cIGZString *>(caption));
    return true;
}

} // namespace ui_text

namespace {

constexpr uint32_t kDialogScriptId = 0x2cdb7cbd;
constexpr uint32_t kImageResourceIid = 0x20732180;
constexpr uint32_t kImageGroupId = 0x499db772;
constexpr uint32_t kFallbackFontId = 0x68963c4c;

constexpr uint32_t kProgressMovedMessage = 0x4b42dcc7;
constexpr uint32_t kCommandButtonClick = 0x287259f6;
constexpr uint32_t kModalPropertyId = 0x030053d7;

constexpr uint32_t kChildTitle = 0xa9000001;
constexpr uint32_t kChildPicture = 0xa9000003;
constexpr uint32_t kChildBottomText = 0xa9000004;
constexpr uint32_t kChildButtonA = 0xa9000005;
constexpr uint32_t kChildButtonB = 0xa9000006;
constexpr uint32_t kChildStepLabel = 0xa9000007;
constexpr uint32_t kChildScrollbar = 0xa9000008;
constexpr uint32_t kChildViewport = 0xa9000009;
constexpr uint32_t kChildContent = 0xa900000a;
constexpr uint32_t kChildTopText = 0xa900000b;
constexpr uint32_t kChildFrame = 0x4d90effc;

constexpr uint16_t kModalOkTable = 0xcb;
constexpr uint16_t kModalOkEntry = 3;
constexpr uint32_t kModalOkGroup = 0x7f3a262a;

constexpr int32_t kMaxContentHeight = 0x100;
constexpr int32_t kScrollStep = 12;

ifaces::cIGZWin *AsWinIface(void *win)
{
    return static_cast<ifaces::cIGZWin *>(win);
}

} // namespace

// 0x7c8773 (62 bytes)
cTSWinProcTutorialProgressDialog::cTSWinProcTutorialProgressDialog()
    : mLoaded(0), mWindow{nullptr}, mControls{nullptr}, mText()
{
}

// 0x7c87b1 (103 bytes; deleting 0x7c881d)
cTSWinProcTutorialProgressDialog::~cTSWinProcTutorialProgressDialog()
{
    if (mControls.mObject) static_cast<cIGZUnknown *>(mControls.mObject)->Release();
    if (mWindow.mObject) static_cast<cIGZUnknown *>(mWindow.mObject)->Release();
}

// 0x7c883c (85 bytes)
bool cTSWinProcTutorialProgressDialog::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == kProgressMovedMessage) {
        auto *content = static_cast<ifaces::cIGZWin *>(
            AsWinIface(mWindow.mObject)->GetChildWindowFromIDRecursive(kChildContent));
        if (content) {
            content->MoveTo(0, -static_cast<int32_t>(message->param3));
            content->Invalidate();
        }
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

// 0x7c9350 (17 bytes)
bool cTSWinProcTutorialProgressDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow.Assign(window);
    return false;
}

// slot 7 (folded 0x674378, 15 bytes)
bool cTSWinProcTutorialProgressDialog::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow.Assign(nullptr);
    return true;
}

// 0x7c9361 (79 bytes)
bool cTSWinProcTutorialProgressDialog::OnCommand(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->param1 != kCommandButtonClick) return false;
    if (message->param2 == kChildButtonA || message->param2 == kChildButtonB) {
        ifaces::cIGZWin *window = AsWinIface(mWindow.mObject);
        if (window->IsFlagSet(0x1000)) {
            ServiceCallWithHeld(window, message->param2);
        }
    }
    return true;
}

// 0x7c9348 (8 bytes)
bool cTSWinProcTutorialProgressDialog::Dismiss()
{
    Unload();
    return true;
}

// 0x7c8891 (147 bytes)
bool cTSWinProcTutorialProgressDialog::Unload()
{
    if (mWindow.mObject) {
        ifaces::cIGZWin *window = AsWinIface(mWindow.mObject);
        window->Hide();
        cRZAutoRefCount<cIGZWinProcHost> host;
        if (window->QueryInterface(cIGZWinProcHost::kIID, host.AsPPVoid())) {
            host->SetWinProc(nullptr);
        }
        mWindow.Assign(nullptr);
    }
    mControls.Assign(nullptr);
    return true;
}

// 0x7c8924 (35 bytes)
void cTSWinProcTutorialProgressDialog::SetShown(bool shown)
{
    ifaces::cIGZWin *window = AsWinIface(mWindow.mObject);
    if (!window) return;
    if (shown) window->SetVisible(1);
    else window->Hide();
}

// 0x7c8947 (2561 bytes)
bool cTSWinProcTutorialProgressDialog::Show(const cIGZString *, const cIGZString *title, const cRZString *bodyText,
                                            uint32_t pictureInstance, int32_t step, int32_t total, bool modal)
{
    struct ScopedWinMgr {
        ServiceQueryHolder holder{};
        ScopedWinMgr() { holder.QueryWithIdsA(); }
        ~ScopedWinMgr() { holder.ReleaseObject(); }
        ScopedWinMgr(const ScopedWinMgr &) = delete;
        ScopedWinMgr &operator=(const ScopedWinMgr &) = delete;
    };

    auto *winMgrD = static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD());
    auto *mainWin = static_cast<ifaces::cIGZWin *>(winMgrD->GetMainWindow());

    ScopedWinMgr winMgrScope;
    if (!winMgrScope.holder.mObject) return false;

    if (mControls.mObject) Unload();
    mControls.Assign(nullptr);

    cIGZScriptableControlSet *ctrlSet = nullptr;
    if (!LoadUIScript(kDialogScriptId, As<cIGZUnknown>(mainWin), nullptr, &ctrlSet, true)) return false;
    mControls.mObject = ctrlSet;
    if (!ctrlSet) return false;

    auto *rootWin = static_cast<ifaces::cIGZWin *>(static_cast<void *>(ctrlSet->GetWindowAt(0)));
    if (!rootWin) return false;

    cRZAutoRefCount<cIGZWinProcHost> host;
    if (!rootWin->QueryInterface(cIGZWinProcHost::kIID, host.AsPPVoid())) return false;
    host->SetWinProc(this);

    auto *viewportWin = static_cast<ifaces::cIGZWin *>(rootWin->GetChildWindowFromIDRecursive(kChildViewport));
    auto *contentWin = static_cast<ifaces::cIGZWin *>(rootWin->GetChildWindowFromIDRecursive(kChildContent));
    auto *stepLabelWin = static_cast<ifaces::cIGZWin *>(rootWin->GetChildWindowFromIDRecursive(kChildStepLabel));
    auto *frameWin = static_cast<ifaces::cIGZWin *>(rootWin->GetChildWindowFromIDRecursive(kChildFrame));

    ui_text::SetChildCaption(rootWin, kChildTitle, title);

    if (mText.Strlen() == 0) {
        mText = *static_cast<cIGZString *>(stepLabelWin->GetCaption());
    }
    cRZString stepCaption("");
    if (total > 1) {
        stepCaption.Sprintf(mText.ToChar(), step, total);
    }
    stepLabelWin->SetCaption(stepCaption.AsInterface());

    int32_t picWidthPadded = 0;
    int32_t picHeightPadded = 0;
    cRZAutoRefCount<cIGZWinBitmap> picBmp;
    if (rootWin->GetChildInterfaceRecursive(kChildPicture, cIGZWinBitmap::kIID, picBmp.AsPPVoid())) {
        if (pictureInstance != 0) {
            cRZAutoRefCount<cIGZLegacyImage> image;
            if (ui_image::LoadUIImageResource(pictureInstance, kImageResourceIid, image.AsPPVoid(), kImageGroupId)) {
                picBmp->SetImage(image.Get());
                auto *picWin = AsWinIface(picBmp->GetWindow());
                const int32_t imgH = image->GetHeight();
                const int32_t imgW = image->GetWidth();
                picWin->SetSize(imgW, imgH);
                picWidthPadded = image->GetWidth() + 8;
                picHeightPadded = image->GetHeight() + 8;
            }
        }
        AsWinIface(picBmp->GetWindow())->SetFlag(1, picWidthPadded != 0 ? 1u : 0u);
    }

    if (modal) {
        if (auto *btnA = static_cast<ifaces::cIGZWin *>(rootWin->GetChildWindowFromIDRecursive(kChildButtonA))) {
            btnA->Hide();
        }
        cRZAutoRefCount<cIGZWinBtn> btnB;
        rootWin->GetChildInterfaceRecursive(kChildButtonB, cIGZWinBtn::kIID, btnB.AsPPVoid());
        if (btnB) {
            cTSString okLabel;
            okLabel.Construct(kModalOkTable, kModalOkEntry, kModalOkGroup, cTSString::kStringTableType);
            btnB->SetCaption(okLabel.AsInterface());
            okLabel.Destruct();
        }
    }

    cRZAutoRefCount<cIGZWinText> topText;
    cRZAutoRefCount<cIGZWinText> bottomText;
    if (rootWin->GetChildInterfaceRecursive(kChildTopText, cIGZWinText::kIID, topText.AsPPVoid()) &&
        rootWin->GetChildInterfaceRecursive(kChildBottomText, cIGZWinText::kIID, bottomText.AsPPVoid())) {
        uint32_t fontId = 0;
        topText->GetFontID(&fontId);
        auto *ctrlMgr = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB());
        auto *font = As<cIGZFont>(ctrlMgr->GetFont(fontId));
        if (!font) {
            ctrlMgr = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB());
            font = As<cIGZFont>(ctrlMgr->GetFont(kFallbackFontId));
        }

        const int32_t lineSpacing = font->GetLineSpacing();
        const int32_t topY = AsWinIface(topText->GetWindow())->GetTop();
        const int32_t fullLeft = AsWinIface(bottomText->GetWindow())->GetLeft();
        const int32_t fullRight = AsWinIface(bottomText->GetWindow())->GetRight();
        const int32_t besideLeft = fullLeft + picWidthPadded;
        int8_t marginX = 0;
        int8_t marginY = 0;
        topText->GetMargins(&marginX, &marginY);

        if (picWidthPadded == 0) {
            const uint32_t lines = font->CountLines(
                bodyText->ToChar(), bodyText->Strlen(),
                static_cast<uint32_t>((fullRight - fullLeft) - 2 * static_cast<int32_t>(marginX)));
            AsWinIface(topText->GetWindow())->Hide();
            AsWinIface(bottomText->GetWindow())
                ->SetArea(fullLeft, topY, fullRight,
                          static_cast<int32_t>(lines) * lineSpacing + topY + 2 * static_cast<int32_t>(marginY));
            AsWinIface(bottomText->GetWindow())->SetCaption(const_cast<cIGZString *>(bodyText->AsInterface()));
            AsWinIface(bottomText->GetWindow())->SetVisible(1);
        } else {
            const int32_t besideLines = picHeightPadded / lineSpacing + 1;
            const int32_t besideWidth = fullRight - besideLeft;
            const int32_t totalLinesBeside = static_cast<int32_t>(font->CountLines(
                bodyText->ToChar(), bodyText->Strlen(),
                static_cast<uint32_t>(besideWidth - 2 * static_cast<int32_t>(marginX))));

            if (besideLines > 0 && totalLinesBeside > besideLines + 2) {
                const int32_t splitPos = ui_text::MeasureCharsFittingLines(
                    font, bodyText->AsInterface(), besideWidth - 2 * static_cast<int32_t>(marginX), besideLines);
                const int32_t splitH = font->GetLineSpacing() * besideLines;

                {
                    auto *tWin = AsWinIface(topText->GetWindow());
                    cRZString leftPart;
                    Sub(*bodyText).Left(&leftPart, static_cast<uint32_t>(splitPos));
                    tWin->SetCaption(leftPart.AsInterface());
                }
                {
                    auto *bWin = AsWinIface(bottomText->GetWindow());
                    cRZString rightPart;
                    Sub(*bodyText).Mid(&rightPart, static_cast<uint32_t>(splitPos), 0xffffffffu);
                    bWin->SetCaption(rightPart.AsInterface());
                }
                AsWinIface(bottomText->GetWindow())->SetVisible(1);

                const char *tailPtr = bodyText->mString.c_str() + splitPos;
                const uint32_t tailLen = bodyText->Strlen() - static_cast<uint32_t>(splitPos);
                const uint32_t bottomLines = font->CountLines(
                    tailPtr, tailLen,
                    static_cast<uint32_t>((fullRight - 2 * static_cast<int32_t>(marginX)) - fullLeft));

                AsWinIface(topText->GetWindow())
                    ->SetArea(besideLeft, topY, fullRight, splitH + 2 * static_cast<int32_t>(marginY) + topY);
                AsWinIface(bottomText->GetWindow())
                    ->SetArea(fullLeft, topY + splitH, fullRight,
                              static_cast<int32_t>(bottomLines) * lineSpacing + splitH +
                                  4 * static_cast<int32_t>(marginY) + topY);
            } else {
                AsWinIface(topText->GetWindow())->SetCaption(const_cast<cIGZString *>(bodyText->AsInterface()));
                AsWinIface(topText->GetWindow())
                    ->SetArea(besideLeft, topY, fullRight,
                              totalLinesBeside * lineSpacing + topY + 2 * static_cast<int32_t>(marginY));
                auto *tWin = AsWinIface(topText->GetWindow());
                auto *bWin = AsWinIface(bottomText->GetWindow());
                bWin->SetArea(fullLeft, topY, fullRight, tWin->GetBottom());
                AsWinIface(bottomText->GetWindow())->Hide();
            }
            AsWinIface(topText->GetWindow())->SetVisible(1);
        }

        const int32_t minContentH = picHeightPadded + 4;
        const int32_t bottomEdge = AsWinIface(bottomText->GetWindow())->GetBottom();
        const int32_t finalContentH = (bottomEdge < minContentH) ? minContentH : bottomEdge;
        contentWin->SetSize(contentWin->GetWidth(), finalContentH);
    }

    int32_t cappedH = contentWin->GetHeight();
    if (cappedH > kMaxContentHeight) cappedH = kMaxContentHeight;
    int32_t growth = cappedH - viewportWin->GetHeight();
    if (growth < 0) growth = 0;

    {
        const int32_t h = rootWin->GetHeight() + growth;
        rootWin->SetSize(rootWin->GetWidth(), h);
    }
    if (frameWin) {
        const int32_t h = frameWin->GetHeight() + growth;
        frameWin->SetSize(frameWin->GetWidth(), h);
    }
    {
        const int32_t h = viewportWin->GetHeight() + growth;
        viewportWin->SetSize(viewportWin->GetWidth(), h);
    }
    {
        const int32_t top = stepLabelWin->GetTop() + growth;
        stepLabelWin->MoveTo(stepLabelWin->GetLeft(), top);
    }

    cRZAutoRefCount<cIGZWinScrollbar2> scrollbar;
    if (rootWin->GetChildInterfaceRecursive(kChildScrollbar, cIGZWinScrollbar2::kIID, scrollbar.AsPPVoid())) {
        auto *sbWinH = AsWinIface(scrollbar->GetWindow());
        auto *sbWinW = AsWinIface(scrollbar->GetWindow());
        auto *sbWinSet = AsWinIface(scrollbar->GetWindow());
        const int32_t sbH = sbWinH->GetHeight() + growth;
        sbWinSet->SetSize(sbWinW->GetWidth(), sbH);
        scrollbar->SetMaxValue(contentWin->GetHeight(), true);
        scrollbar->SetVisibleRange(viewportWin->GetHeight(), true);
        scrollbar->SetPageOverlap(kScrollStep);
        scrollbar->SetIncrement(kScrollStep);
        scrollbar->SetValue(0, false);
    }

    auto *winMgr = static_cast<ifaces::cIGZWinMgr *>(winMgrScope.holder.mObject);
    if (auto *wmMain = static_cast<ifaces::cIGZWin *>(winMgr->GetMainWindow())) {
        const int32_t rw = rootWin->GetWidth();
        const int32_t mw = wmMain->GetWidth();
        rootWin->MoveTo(mw - rw - 6, 8);
    }

    contentWin->MoveTo(0, 0);
    contentWin->Invalidate();
    rootWin->SetVisible(1);
    mLoaded = 1;

    if (modal) {
        auto *toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
        toolbar->PushPause();
        auto *flagVar = new cRZVariant(true);
        rootWin->SetProperty(kModalPropertyId, reinterpret_cast<ifaces::cIGZVariant *>(flagVar));
        static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD())->DoModal(rootWin);
        Unload();
        toolbar->PopPause();
    }

    return true;
}

namespace cTSWinProcTutorialProgressDialogAdapters {

cTSWinProcTutorialProgressDialog *__fastcall DeletingDestruct(void *self, void *, uint32_t flags)
{
    auto *obj = static_cast<cTSWinProcTutorialProgressDialog *>(self);
    obj->cTSWinProcTutorialProgressDialog::~cTSWinProcTutorialProgressDialog();
    if (flags & 1u) ::operator delete(obj);
    return obj;
}

bool __fastcall DoWinProcMessage(void *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return static_cast<cTSWinProcTutorialProgressDialog *>(self)
        ->cTSWinProcTutorialProgressDialog::DoWinProcMessage(window, message);
}

bool __fastcall OnGenMessage5(void *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return static_cast<cTSWinProcTutorialProgressDialog *>(self)
        ->cTSWinProcTutorialProgressDialog::OnGenMessage5(window, message);
}

bool __fastcall OnCommand(void *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return static_cast<cTSWinProcTutorialProgressDialog *>(self)
        ->cTSWinProcTutorialProgressDialog::OnCommand(window, message);
}

bool __fastcall Dismiss(void *self, void *)
{
    return static_cast<cTSWinProcTutorialProgressDialog *>(self)->cTSWinProcTutorialProgressDialog::Dismiss();
}

bool __fastcall Show(void *self, void *, const cIGZString *episodeTitle, const cIGZString *title, const cRZString *bodyText,
                     uint32_t pictureInstance, int32_t step, int32_t total, uint32_t modal)
{
    return static_cast<cTSWinProcTutorialProgressDialog *>(self)->cTSWinProcTutorialProgressDialog::Show(
        episodeTitle, title, bodyText, pictureInstance, step, total, (modal & 0xffu) != 0);
}

bool __fastcall Unload(void *self, void *)
{
    return static_cast<cTSWinProcTutorialProgressDialog *>(self)->cTSWinProcTutorialProgressDialog::Unload();
}

void __fastcall SetShown(void *self, void *, uint32_t shown)
{
    static_cast<cTSWinProcTutorialProgressDialog *>(self)->cTSWinProcTutorialProgressDialog::SetShown(
        (shown & 0xffu) != 0);
}

} // namespace cTSWinProcTutorialProgressDialogAdapters
