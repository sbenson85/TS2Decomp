// cTSWinTextNotification (src/ui/cTSWinTextNotification.h) and shared text-wrap helper 0x6c76d9.
#include "ui/cTSWinTextNotification.h"

#include "gz/LoadUIScript.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZString.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeSim.h"
#include "rz/MiscHelpersB.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "rz/cRZStringSub.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSObjectSelector.h"
#include "ui/cIGZUIDefaults.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIPropertyTable.h"

#include <new>

#pragma comment(linker, "/alternatename:_ts2_cTSWinTextNotification_vftable=??_7cTSWinTextNotification@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinTextNotification_notif_vftable=??_7cTSWinTextNotification@@6BcITSWinNotification@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinTextNotification_text_vftable=??_7cTSWinTextNotification@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinTextNotification_Constructor=??0cTSWinTextNotification@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinTextNotification_Destructor=??1cTSWinTextNotification@@UAE@XZ")

namespace ui_text {

// 0x6c76d9 (82 bytes, __cdecl)
int32_t __cdecl MeasureCharsFittingLines(cIGZFont *font, const cIGZString *text, int32_t width, int32_t maxLines)
{
    const char *cursor = text->ToChar();
    uint32_t remaining = text->Strlen();
    int32_t total = 0;
    for (int32_t line = 0; line < maxLines; ++line) {
        const uint32_t consumed = font->BreakLine(cursor, remaining, static_cast<uint32_t>(width), nullptr, 2);
        if (consumed == 0) break;
        cursor += consumed;
        remaining -= consumed;
        total += static_cast<int32_t>(consumed);
    }
    return total;
}

} // namespace ui_text

namespace {

constexpr uint32_t kNotificationScriptId = 0x8c354a82;
constexpr uint32_t kCommandButtonClick = 0x287259f6;

constexpr uint32_t kLayoutBranch0 = 0xa0000000;
constexpr uint32_t kLayoutBranch1 = 0xb0000000;
constexpr uint32_t kLayoutBranch2 = 0xc0000000;

constexpr uint32_t kChildBottomBar = 0x1000;
constexpr uint32_t kChildCloseBtn = 0x2000;
constexpr uint32_t kChildPrimaryThumbBtn = 0x3000;
constexpr uint32_t kChildPrimaryThumbTarget = 0x3001;
constexpr uint32_t kChildSecondaryThumbBtn = 0x3100;
constexpr uint32_t kChildSecondaryThumbTarget = 0x3101;
constexpr uint32_t kChildTextFrame = 0x4000;
constexpr uint32_t kChildFooterA = 0x5000;
constexpr uint32_t kChildPrimaryText = 0x6000;
constexpr uint32_t kChildOverflowText = 0x6001;
constexpr uint32_t kChildFooterB = 0x7000;
constexpr uint32_t kChildDismissBtn = 0x8000;
constexpr uint32_t kChildActionBtn = 0x9000;
constexpr uint32_t kChildProperties = 0xa000;

cITSWinProcThumbnail *CreateThumbnailProc()
{
    return new cTSWinProcThumbnail();
}

cTSWinTextNotification *FromTextFace(void *face)
{
    if (!face) return nullptr;
    return reinterpret_cast<cTSWinTextNotification *>(static_cast<uint8_t *>(face) -
                                                      cTSWinTextNotification::kTextFaceOffset);
}

ifaces::cIGZWin *AsWinIface(cIGZWin *win)
{
    return reinterpret_cast<ifaces::cIGZWin *>(win);
}

// Selects the thumbnail button window whose space competes with the text box: secondary thumbnail if visible, else
// primary thumbnail if visible in layout 1 or 2.
ifaces::cIGZWin *SelectVisibleSideThumbWindow(const cTSWinTextNotification &self)
{
    cIGZWinBtn *chosen = nullptr;
    if (auto *secondary = static_cast<cIGZWinBtn *>(self.mSecondaryThumbBtn.mObject)) {
        if (AsWinIface(secondary->GetWindow())->IsVisible()) chosen = secondary;
    }
    if (!chosen) {
        if (auto *primary = static_cast<cIGZWinBtn *>(self.mPrimaryThumbBtn.mObject)) {
            if (AsWinIface(primary->GetWindow())->IsVisible() && (self.mLayoutType == 1 || self.mLayoutType == 2)) {
                chosen = primary;
            }
        }
    }
    if (!chosen) return nullptr;
    ifaces::cIGZWin *win = AsWinIface(chosen->GetWindow());
    if (!win || !win->IsVisible()) return nullptr;
    return win;
}

} // namespace

// 0x6c7633 (67 bytes, __cdecl)
cITSWinTextNotification *__cdecl cTSWinTextNotification::Create()
{
    auto *obj = new cTSWinTextNotification();
    return static_cast<cITSWinTextNotification *>(obj);
}

// 0x6c72e8 (171 bytes)
cTSWinTextNotification::cTSWinTextNotification()
    // DEVIATION(init): 0x6c72e8 leaves mInitialWidth..mObjectId (+0x150..+0x18c) uninitialized until LoadLayout/SetContent;
    // zero-initialized here so standalone objects never read indeterminate bytes.
    : mInitialWidth(0), mMaxWidth(0), mInitialHeight(0), mTextMarginLeft(0), mTextMarginTop(0), mTextMarginRight(0),
      mTextMarginBottom(0), mFrameDeltaLeft(0), mFrameDeltaTop(0), mFrameDeltaRight(0), mFrameDeltaBottom(0),
      mMinTextHeight(0), mMinTextWidth(0), mMaxTextWidth(0), mLayoutType(0), mObjectId(0), mTokenInfo{nullptr},
      mControlSet{nullptr}, mPrimaryThumbBtn{nullptr}, mPrimaryThumbProc{nullptr}, mSecondaryThumbBtn{nullptr},
      mSecondaryThumbProc{nullptr}, mPrimaryText{nullptr}, mOverflowText{nullptr}, mTextFrame{nullptr},
      mFooterA{nullptr}, mFooterB{nullptr}, mLayoutRoot{nullptr}, mBottomBar{nullptr}, mCloseBtn{nullptr},
      mDismissBtn{nullptr}, mActionBtn{nullptr}
{
}

// 0x6c7393 (408 bytes; deleting 0x6c7530)
cTSWinTextNotification::~cTSWinTextNotification() noexcept
{
    auto release = [](RZUnknownSlot &slot) {
        if (slot.mObject) static_cast<cIGZUnknown *>(slot.mObject)->Release();
    };
    release(mActionBtn);
    release(mDismissBtn);
    release(mCloseBtn);
    release(mBottomBar);
    release(mLayoutRoot);
    release(mFooterB);
    release(mFooterA);
    release(mTextFrame);
    release(mOverflowText);
    release(mPrimaryText);
    release(mSecondaryThumbProc);
    release(mSecondaryThumbBtn);
    release(mPrimaryThumbProc);
    release(mPrimaryThumbBtn);
    release(mControlSet);
    release(mTokenInfo);
}

// 0x6c7ce8 (64 bytes)
bool cTSWinTextNotification::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cITSWinTextNotification::kIid) {
        *ppv = static_cast<cITSWinTextNotification *>(this);
        AddRef();
        return true;
    }
    return cTSWinNotification::QueryInterface(riid, ppv);
}

// 0x6c8654 (207 bytes)
bool cTSWinTextNotification::Teardown()
{
    // Matches the exact release order in 0x6c8654: thumbnail procs are cleared before their buttons.
    mTokenInfo.Assign(nullptr);
    mControlSet.Assign(nullptr);
    mPrimaryThumbProc.Assign(nullptr);
    mPrimaryThumbBtn.Assign(nullptr);
    mSecondaryThumbProc.Assign(nullptr);
    mSecondaryThumbBtn.Assign(nullptr);
    mPrimaryText.Assign(nullptr);
    mOverflowText.Assign(nullptr);
    mTextFrame.Assign(nullptr);
    mFooterA.Assign(nullptr);
    mFooterB.Assign(nullptr);
    mLayoutRoot.Assign(nullptr);
    mBottomBar.Assign(nullptr);
    mCloseBtn.Assign(nullptr);
    mDismissBtn.Assign(nullptr);
    mActionBtn.Assign(nullptr);
    return cTSWinNotification::Teardown();
}

// 0x6c76ca (10 bytes; shared by slots 155 and 156)
bool cTSWinTextNotification::OnMouseDown(int32_t, int32_t, uint32_t)
{
    FocusObject();
    return true;
}

bool cTSWinTextNotification::OnMouseDownR(int32_t x, int32_t y, uint32_t keys)
{
    return OnMouseDown(x, y, keys);
}

// 0x6c767c (78 bytes)
bool cTSWinTextNotification::OnCommand(uint32_t command, uint32_t controlId)
{
    if (command != kCommandButtonClick) return false;
    switch (controlId) {
    case kChildCloseBtn:
    case kChildDismissBtn:
        static_cast<cITSWinNotification *>(this)->SetTimedOut(true);
        return true;
    case kChildPrimaryThumbBtn:
        FocusObject();
        return true;
    case kChildActionBtn:
        TriggerActionTree();
        return true;
    default:
        return false;
    }
}

// 0x6c756c (199 bytes)
void cTSWinTextNotification::FocusObject()
{
    auto *info = static_cast<cITSObjectSelector *>(mTokenInfo.mObject);
    if (!info) return;
    auto *toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (!toolbar) return;
    cITSGlobals *globals = TSGlobals();
    if (!globals) return;
    ifaces::GscObjectTable *table = globals->GetObjectTable();
    if (!table) return;

    if (info->IsPortalType()) {
        void *found = table->FindObjectByHandle(static_cast<uint32_t>(info->GetGUID()));
        if (found) toolbar->FollowPerson(static_cast<ifaces::cITSPerson *>(found));
        return;
    }

    ifaces::cTSObject *obj = nullptr;
    if (mObjectId != 0) obj = static_cast<ifaces::cTSObject *>(table->FindObject(static_cast<int32_t>(mObjectId)));
    if (!obj) {
        obj = table->FindObjectWithGuid(static_cast<uint32_t>(info->GetGUID()));
        if (!obj) return;
    }
    const int16_t objId = static_cast<int16_t>(obj->GetObjectId());
    toolbar->GoToObject(static_cast<uint32_t>(static_cast<int32_t>(objId)));
}

// 0x7ad0fa (172 bytes)
bool cTSWinTextNotification::TriggerActionTree()
{
    if (mPairFirst == 0 || mPairSecond == 0) return false;
    cITSGlobals *globals = TSGlobals();
    if (!globals) return false;
    ifaces::GscObjectTable *table = globals->GetObjectTable();
    if (!table) return false;
    auto *obj = static_cast<ifaces::cTSObject *>(
        table->FindObject(static_cast<int32_t>(static_cast<int16_t>(mPairSecond))));
    if (!obj) return false;
    uint16_t args[4]{0, 0, 0, 0};
    ifaces::cTSTreeSim *sim = obj->GetTreeSim();
    auto *owner = obj->GetTreeOwner();
    return sim->CallTree(owner, 0, mPairFirst, mPairSecond, 3, args, 0, 0) != 0;
}

// 0x6c8556 (254 bytes)
bool cTSWinTextNotification::ConfigureThumbnail(cITSWinProcThumbnail *proc, cIGZWinBtn *btn, void *object,
                                                cITSObjectSelector *info, bool useSmallIcon)
{
    if (!proc || !btn) return false;
    proc->SetUseSmallIcon(useSmallIcon);
    const bool ok = object ? proc->SetObject(static_cast<cIGZUnknown *>(object)) : proc->SetObjectInfo(info);
    if (!ok) {
        AsWinIface(btn->GetWindow())->Hide();
    } else {
        AsWinIface(btn->GetWindow())->SetVisible(1);
        if (info) {
            cRZString tip;
            if (info->IsPortalType()) {
                // Inline of 0x549f80 (CASObjectForId) with null guard against UB.
                if (cITSGlobals *globals = TSGlobals()) {
                    if (auto *mgr = globals->GetNeighborManager()) {
                        // DEVIATION(ub): 0x6c85f0 dereferences FindNeighborByKey without null check; guarded here.
                        if (auto *nbr = reinterpret_cast<cITSNeighbor *>(
                                mgr->FindNeighborByKey(static_cast<uint32_t>(info->GetGUID())))) {
                            nbr->BuildDisplayName(&tip);
                        }
                    }
                }
            } else {
                info->CopyCatalogName(&tip);
            }
            btn->SetTooltip(&tip);
        }
    }
    return true;
}

// 0x6c777b (1389 bytes)
bool cTSWinTextNotification::LoadLayout(uint32_t layoutId)
{
    mControlSet.Assign(nullptr);
    cIGZScriptableControlSet *controlSet = nullptr;
    if (!LoadUIScript(kNotificationScriptId, static_cast<cIGZUnknown *>(static_cast<cGZWin *>(this)), nullptr,
                      &controlSet, true)) {
        return false;
    }
    mControlSet.mObject = controlSet;

    mLayoutType = layoutId;
    SetChildFlagNotify(Self(), kLayoutBranch0, mLayoutType == 0 ? 1u : 0u, 0);
    SetChildFlagNotify(Self(), kLayoutBranch1, mLayoutType == 1 ? 1u : 0u, 0);
    SetChildFlagNotify(Self(), kLayoutBranch2, mLayoutType == 2 ? 1u : 0u, 0);

    for (uint32_t branchId : {kLayoutBranch0, kLayoutBranch1, kLayoutBranch2}) {
        if (auto *child = GetChildWindowFromIDRecursive(branchId)) {
            if (!child->IsVisible()) DestroyWindow(child);
        }
    }

    if (mLayoutType == 0) {
        mLayoutRoot.Assign(GetChildWindowFromID(kLayoutBranch0));
    } else if (mLayoutType == 1) {
        mLayoutRoot.Assign(GetChildWindowFromID(kLayoutBranch1));
    } else if (mLayoutType == 2) {
        mLayoutRoot.Assign(GetChildWindowFromID(kLayoutBranch2));
    }

    auto *root = static_cast<ifaces::cIGZWin *>(mLayoutRoot.mObject);
    if (!root) return false;

    mBottomBar.Assign(root->GetChildWindowFromID(kChildBottomBar));
    mCloseBtn.Assign(root->GetChildWindowFromID(kChildCloseBtn));
    mDismissBtn.Assign(root->GetChildWindowFromID(kChildDismissBtn));
    mActionBtn.Assign(root->GetChildWindowFromID(kChildActionBtn));
    mTextFrame.Assign(root->GetChildWindowFromID(kChildTextFrame));
    mFooterA.Assign(root->GetChildWindowFromID(kChildFooterA));
    mFooterB.Assign(root->GetChildWindowFromID(kChildFooterB));

    root->MoveTo(0, 0);
    const int32_t rootH = root->GetHeight();
    const int32_t rootW = root->GetWidth();
    SetSize(rootW, rootH);

    mInitialWidth = GetWidth();
    mMaxWidth = GetWidth();
    mInitialHeight = GetHeight();

    cTSUIPropertyTable props;
    if (props.LoadFromChild(reinterpret_cast<cIGZWin *>(root), kChildProperties) && props.Has("kMaxWidth")) {
        mMaxWidth = static_cast<int32_t>(props.GetNumber("kMaxWidth", false));
    }

    mPrimaryThumbBtn.Assign(nullptr);
    void *rawPrimaryBtn = nullptr;
    const bool hasPrimaryBtn = root->GetChildInterface(kChildPrimaryThumbBtn, cIGZWinBtn::kIID, &rawPrimaryBtn);
    mPrimaryThumbBtn.mObject = rawPrimaryBtn;
    if (hasPrimaryBtn) {
        mPrimaryThumbProc.Assign(CreateThumbnailProc());
        if (auto *proc = static_cast<cITSWinProcThumbnail *>(mPrimaryThumbProc.mObject)) {
            auto *btn = static_cast<cIGZWinBtn *>(mPrimaryThumbBtn.mObject);
            proc->AttachToChild(btn->GetWindow(), kChildPrimaryThumbTarget);
        }
    }

    mSecondaryThumbBtn.Assign(nullptr);
    void *rawSecondaryBtn = nullptr;
    const bool hasSecondaryBtn = root->GetChildInterface(kChildSecondaryThumbBtn, cIGZWinBtn::kIID, &rawSecondaryBtn);
    mSecondaryThumbBtn.mObject = rawSecondaryBtn;
    if (hasSecondaryBtn) {
        mSecondaryThumbProc.Assign(CreateThumbnailProc());
        if (auto *proc = static_cast<cITSWinProcThumbnail *>(mSecondaryThumbProc.mObject)) {
            auto *btn = static_cast<cIGZWinBtn *>(mSecondaryThumbBtn.mObject);
            proc->AttachToChild(btn->GetWindow(), kChildSecondaryThumbTarget);
        }
    }

    mPrimaryText.Assign(nullptr);
    void *rawPrimaryText = nullptr;
    const bool hasPrimaryText = root->GetChildInterface(kChildPrimaryText, cIGZWinText::kIID, &rawPrimaryText);
    mPrimaryText.mObject = rawPrimaryText;
    if (!hasPrimaryText) return false;

    mOverflowText.Assign(nullptr);
    void *rawOverflowText = nullptr;
    root->GetChildInterface(kChildOverflowText, cIGZWinText::kIID, &rawOverflowText);
    mOverflowText.mObject = rawOverflowText;

    auto *primaryText = static_cast<cIGZWinText *>(mPrimaryText.mObject);
    mTextMarginLeft = AsWinIface(primaryText->GetWindow())->GetLeft();
    mTextMarginTop = AsWinIface(primaryText->GetWindow())->GetTop();
    {
        ifaces::cIGZWin *textWin = AsWinIface(primaryText->GetWindow());
        const int32_t myW = GetWidth();
        mTextMarginRight = myW - textWin->GetRight();
    }
    {
        const int32_t textBottom = AsWinIface(primaryText->GetWindow())->GetBottom();
        mTextMarginBottom = GetHeight() - textBottom;
    }

    mMinTextHeight = mInitialHeight - mTextMarginBottom - mTextMarginTop;
    mMinTextWidth = mInitialWidth - mTextMarginLeft - mTextMarginRight;
    mMaxTextWidth = mMaxWidth - mTextMarginLeft - mTextMarginRight;

    if (auto *frame = static_cast<ifaces::cIGZWin *>(mTextFrame.mObject)) {
        ifaces::cIGZWin *textWin = AsWinIface(primaryText->GetWindow());
        mFrameDeltaLeft = textWin->GetLeft() - frame->GetLeft();
        textWin = AsWinIface(primaryText->GetWindow());
        mFrameDeltaTop = textWin->GetTop() - frame->GetTop();
        textWin = AsWinIface(primaryText->GetWindow());
        mFrameDeltaRight = textWin->GetRight() - frame->GetRight();
        textWin = AsWinIface(primaryText->GetWindow());
        mFrameDeltaBottom = textWin->GetBottom() - frame->GetBottom();
    }
    return true;
}

// 0x6c772b (75 bytes)
void cTSWinTextNotification::GetText(cIGZString *out)
{
    if (auto *primary = static_cast<cIGZWinText *>(mPrimaryText.mObject)) {
        auto *caption = static_cast<cIGZString *>(AsWinIface(primary->GetWindow())->GetCaption());
        out->operator=(*caption);
    }
    if (auto *overflow = static_cast<cIGZWinText *>(mOverflowText.mObject)) {
        auto *caption = static_cast<cIGZString *>(AsWinIface(overflow->GetWindow())->GetCaption());
        out->Append(*caption);
    }
}

// 0x6c7d49 (2061 bytes)
bool cTSWinTextNotification::SetContent(const cIGZString *text, void *infoArg, uint32_t objectId)
{
    mTokenInfo.Assign(infoArg);
    mObjectId = static_cast<int16_t>(objectId);
    ifaces::cTSObject *foundObj = nullptr;
    if (mObjectId != 0) {
        if (cITSGlobals *globals = TSGlobals()) {
            if (ifaces::GscObjectTable *table = globals->GetObjectTable()) {
                foundObj = static_cast<ifaces::cTSObject *>(table->FindObject(static_cast<int32_t>(mObjectId)));
                if (foundObj) mTokenInfo.Assign(foundObj->GetObjectInfo());
            }
        }
    }

    if (!mControlSet.mObject || !mLayoutRoot.mObject) return false;

    int32_t newWidth = GetWidth();
    int32_t newHeight = GetHeight();

    auto *primaryBtn = static_cast<cIGZWinBtn *>(mPrimaryThumbBtn.mObject);
    auto *primaryProc = static_cast<cITSWinProcThumbnail *>(mPrimaryThumbProc.mObject);
    if (primaryBtn && primaryProc) {
        if (mTokenInfo.mObject == infoArg) {
            ConfigureThumbnail(primaryProc, primaryBtn, foundObj, static_cast<cITSObjectSelector *>(mTokenInfo.mObject),
                               mLayoutType != 0);
        } else {
            ConfigureThumbnail(primaryProc, primaryBtn, nullptr, static_cast<cITSObjectSelector *>(infoArg), false);
        }
    }

    auto *secondaryBtn = static_cast<cIGZWinBtn *>(mSecondaryThumbBtn.mObject);
    auto *secondaryProc = static_cast<cITSWinProcThumbnail *>(mSecondaryThumbProc.mObject);
    if (secondaryBtn && secondaryProc) {
        if (mTokenInfo.mObject == infoArg) {
            ConfigureThumbnail(secondaryProc, secondaryBtn, nullptr, nullptr, true);
        } else {
            ConfigureThumbnail(secondaryProc, secondaryBtn, foundObj,
                               static_cast<cITSObjectSelector *>(mTokenInfo.mObject), true);
        }
    }

    if (auto *primaryText = static_cast<cIGZWinText *>(mPrimaryText.mObject)) {
        uint32_t curWidth = static_cast<uint32_t>(mMinTextWidth);
        uint32_t maxAllowedWidth = static_cast<uint32_t>(mMaxTextWidth);
        int32_t thumbLines = 0;
        int32_t thumbWidth = 0;
        int32_t contentBottom = 0;

        uint32_t fontId = 0;
        primaryText->GetFontID(&fontId);
        auto *uiDefaults = static_cast<cIGZUIDefaults *>(GetCachedServiceObjectB());
        cIGZFont *font = uiDefaults->GetFont(fontId);
        if (font) {
            const int32_t lineSpacing = font->GetLineSpacing();
            int8_t marginX = 0;
            int8_t marginY = 0;
            primaryText->GetMargins(&marginX, &marginY);

            if (ifaces::cIGZWin *thumbWin = SelectVisibleSideThumbWindow(*this)) {
                thumbWidth = thumbWin->GetWidth();
                const int32_t thumbH = thumbWin->GetHeight();
                thumbLines = (thumbH - 1 + lineSpacing) / lineSpacing;
                curWidth -= static_cast<uint32_t>(thumbWidth);
                maxAllowedWidth -= static_cast<uint32_t>(thumbWidth);
            }

            uint32_t lineCount = font->CountLines(text->ToChar(), text->Strlen(),
                                                  curWidth - static_cast<uint32_t>(2 * static_cast<int32_t>(marginX)));
            uint32_t textHeight = lineCount * static_cast<uint32_t>(lineSpacing) +
                                  static_cast<uint32_t>(2 * static_cast<int32_t>(marginY));

            while (textHeight > static_cast<uint32_t>(mMinTextHeight) && curWidth < maxAllowedWidth) {
                curWidth += 5;
                // Matches 0x6c7fa0: clamps against mMaxTextWidth (not maxAllowedWidth).
                if (curWidth > static_cast<uint32_t>(mMaxTextWidth)) curWidth = static_cast<uint32_t>(mMaxTextWidth);
                ifaces::cIGZWin *w1 = AsWinIface(primaryText->GetWindow());
                ifaces::cIGZWin *w2 = AsWinIface(primaryText->GetWindow());
                w2->SetWidth(w1->GetWidth() + 5);

                lineCount = font->CountLines(text->ToChar(), text->Strlen(),
                                             curWidth - static_cast<uint32_t>(2 * static_cast<int32_t>(marginX)));
                textHeight = lineCount * static_cast<uint32_t>(lineSpacing) +
                             static_cast<uint32_t>(2 * static_cast<int32_t>(marginY));
            }

            if (mOverflowText.mObject && thumbLines != 0 && lineCount >= static_cast<uint32_t>(thumbLines + 2)) {
                cRZString fullText(*text);
                cRZString measureCopy(*text);
                const int32_t splitPos = ui_text::MeasureCharsFittingLines(
                    font, &measureCopy, static_cast<int32_t>(curWidth) - 2 * static_cast<int32_t>(marginX), thumbLines);
                const int32_t topHeight = font->GetLineSpacing() * thumbLines;

                {
                    ifaces::cIGZWin *pWin = AsWinIface(primaryText->GetWindow());
                    cRZString leftPart;
                    Sub(fullText).Left(&leftPart, static_cast<uint32_t>(splitPos));
                    pWin->SetCaption(&leftPart);
                }
                AsWinIface(primaryText->GetWindow())
                    ->SetSize(static_cast<int32_t>(curWidth), topHeight + 2 * static_cast<int32_t>(marginY));

                const int32_t bottomWidth = thumbWidth + static_cast<int32_t>(curWidth);
                const uint32_t totalLen = text->Strlen();
                const char *totalPtr = text->ToChar();
                const uint32_t bottomLines =
                    font->CountLines(totalPtr + splitPos, totalLen - static_cast<uint32_t>(splitPos),
                                     static_cast<uint32_t>(bottomWidth - 2 * static_cast<int32_t>(marginX)));
                const int32_t bottomHeight =
                    static_cast<int32_t>(bottomLines) * lineSpacing + 2 * static_cast<int32_t>(marginY);

                auto *overflowText = static_cast<cIGZWinText *>(mOverflowText.mObject);
                {
                    ifaces::cIGZWin *oWin = AsWinIface(overflowText->GetWindow());
                    cRZString rightPart;
                    Sub(fullText).Mid(&rightPart, static_cast<uint32_t>(splitPos), 0xffffffffu);
                    oWin->SetCaption(&rightPart);
                }
                AsWinIface(overflowText->GetWindow())->SetSize(bottomWidth, bottomHeight);

                ifaces::cIGZWin *pWinA = AsWinIface(primaryText->GetWindow());
                ifaces::cIGZWin *pWinB = AsWinIface(primaryText->GetWindow());
                ifaces::cIGZWin *oWin = AsWinIface(overflowText->GetWindow());
                const int32_t overflowY = pWinA->GetBottom() - 2 * static_cast<int32_t>(marginY);
                const int32_t overflowX = pWinB->GetLeft();
                oWin->MoveTo(overflowX, overflowY);

                AsWinIface(overflowText->GetWindow())->SetVisible(1);
                contentBottom = AsWinIface(overflowText->GetWindow())->GetBottom();
            } else {
                primaryText->SetCaption(text);
                const int32_t finalH =
                    (mMinTextHeight < static_cast<int32_t>(textHeight)) ? static_cast<int32_t>(textHeight) : mMinTextHeight;
                AsWinIface(primaryText->GetWindow())->SetSize(static_cast<int32_t>(curWidth), finalH);
                contentBottom = AsWinIface(primaryText->GetWindow())->GetBottom();
                if (auto *overflowText = static_cast<cIGZWinText *>(mOverflowText.mObject)) {
                    AsWinIface(overflowText->GetWindow())->Hide();
                }
            }
        }

        newWidth = AsWinIface(primaryText->GetWindow())->GetRight() + mTextMarginRight;
        newHeight = contentBottom + mTextMarginBottom;

        if (auto *frame = static_cast<ifaces::cIGZWin *>(mTextFrame.mObject)) {
            int32_t rect[4];
            rect[0] = AsWinIface(primaryText->GetWindow())->GetLeft() - mFrameDeltaLeft;
            rect[1] = AsWinIface(primaryText->GetWindow())->GetTop() - mFrameDeltaTop;
            rect[2] = AsWinIface(primaryText->GetWindow())->GetRight() - mFrameDeltaRight;
            rect[3] = contentBottom - mFrameDeltaBottom;

            if (ifaces::cIGZWin *thumbWin = SelectVisibleSideThumbWindow(*this)) {
                thumbWin->MoveTo(mFrameDeltaRight + rect[2], rect[1]);
                rect[2] += thumbWin->GetWidth();
                newWidth += thumbWin->GetWidth();
            }
            frame->SetAreaRect(rect);
        }
    }

    const int32_t dw = newWidth - GetWidth();
    const int32_t dh = newHeight - GetHeight();
    if (dw != 0 || dh != 0) {
        if (auto *bar = static_cast<ifaces::cIGZWin *>(mBottomBar.mObject)) {
            bar->SetWidth(newWidth);
            bar->MoveBy(0, dh);
        }
        if (mPrimaryThumbBtn.mObject && mLayoutType == 0) {
            auto *btn = static_cast<cIGZWinBtn *>(mPrimaryThumbBtn.mObject);
            AsWinIface(btn->GetWindow())->MoveBy(0, dh);
        }
        if (auto *closeBtn = static_cast<ifaces::cIGZWin *>(mCloseBtn.mObject)) {
            closeBtn->MoveBy(0, dh);
            const int32_t deltaX = newWidth - GetWidth();
            const int32_t top = closeBtn->GetTop();
            const int32_t left = closeBtn->GetLeft();
            closeBtn->MoveTo(left + deltaX, top);
        }
        if (auto *footerB = static_cast<ifaces::cIGZWin *>(mFooterB.mObject)) footerB->MoveBy(0, dh);
        if (auto *footerA = static_cast<ifaces::cIGZWin *>(mFooterA.mObject)) footerA->MoveBy(0, dh);
        if (auto *actionBtn = static_cast<ifaces::cIGZWin *>(mActionBtn.mObject)) {
            if (auto *dismissBtn = static_cast<ifaces::cIGZWin *>(mDismissBtn.mObject)) {
                const int32_t actionW = actionBtn->GetWidth();
                const int32_t dismissW = dismissBtn->GetWidth();
                const uint32_t gap = static_cast<uint32_t>(newWidth - actionW - dismissW) / 3u;
                const int32_t actionTop = actionBtn->GetTop();
                actionBtn->MoveTo(static_cast<int32_t>(gap), actionTop + dh);
                const int32_t dismissTop = dismissBtn->GetTop();
                const int32_t actionRight = actionBtn->GetRight();
                dismissBtn->MoveTo(actionRight + static_cast<int32_t>(gap), dismissTop + dh);
            }
        }
        SetSize(newWidth, newHeight);
        static_cast<ifaces::cIGZWin *>(mLayoutRoot.mObject)->SetSize(newWidth, newHeight);
    }
    return true;
}

namespace cTSWinTextNotificationAdapters {

cTSWinTextNotification *__fastcall DeletingDestruct(void *self, void *, uint32_t flags)
{
    auto *obj = static_cast<cTSWinTextNotification *>(self);
    obj->cTSWinTextNotification::~cTSWinTextNotification();
    if (flags & 1u) ::operator delete(obj);
    return obj;
}

bool __fastcall QueryInterface(void *self, void *, uint32_t riid, void **ppv)
{
    return static_cast<cTSWinTextNotification *>(self)->cTSWinTextNotification::QueryInterface(riid, ppv);
}

bool __fastcall Teardown(void *self, void *)
{
    return static_cast<cTSWinTextNotification *>(self)->cTSWinTextNotification::Teardown();
}

bool __fastcall OnMouseDown(void *self, void *, int32_t x, int32_t y, uint32_t keys)
{
    return static_cast<cTSWinTextNotification *>(self)->cTSWinTextNotification::OnMouseDown(x, y, keys);
}

bool __fastcall OnCommand(void *self, void *, uint32_t command, uint32_t controlId)
{
    return static_cast<cTSWinTextNotification *>(self)->cTSWinTextNotification::OnCommand(command, controlId);
}

cITSWinNotification *__fastcall AsNotification(void *face, void *)
{
    auto *obj = FromTextFace(face);
    return obj ? obj->cTSWinTextNotification::AsNotification() : nullptr;
}

bool __fastcall LoadLayout(void *face, void *, uint32_t layoutId)
{
    return FromTextFace(face)->cTSWinTextNotification::LoadLayout(layoutId);
}

void __fastcall GetText(void *face, void *, cIGZString *out)
{
    FromTextFace(face)->cTSWinTextNotification::GetText(out);
}

bool __fastcall SetContent(void *face, void *, const cIGZString *text, void *info, uint32_t objectId)
{
    return FromTextFace(face)->cTSWinTextNotification::SetContent(text, info, objectId);
}

void __fastcall FocusObject(void *self, void *)
{
    static_cast<cTSWinTextNotification *>(self)->FocusObject();
}

bool __fastcall TriggerActionTree(void *self, void *)
{
    return static_cast<cTSWinTextNotification *>(self)->TriggerActionTree();
}

bool __fastcall ConfigureThumbnail(void *self, void *, cITSWinProcThumbnail *proc, cIGZWinBtn *btn, void *object,
                                   cITSObjectSelector *info, uint32_t useSmallIcon)
{
    return static_cast<cTSWinTextNotification *>(self)->ConfigureThumbnail(proc, btn, object, info,
                                                                           (useSmallIcon & 0xffu) != 0);
}

} // namespace cTSWinTextNotificationAdapters
