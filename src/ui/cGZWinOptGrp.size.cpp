#include <bit>
#include <new>

#include "ui/cGZWinOptGrp.h"

#include "gz/WrapInt.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersB.h"
#include "rz/cRZString.h"

#pragma comment(linker, "/alternatename:_ts2_cGZWinOptGrp_vftable=??_7cGZWinOptGrp@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinOptGrp_cIGZWinOptGrp_vftable=??_7cGZWinOptGrp@@6BcGZWinOptGrpFaceBase@@@")
#pragma comment(linker, "/alternatename:_cGZWinOptGrp_Constructor=??0cGZWinOptGrp@@QAE@XZ")

// ---------------------------------------------------------------------------------------------------------
// cGZWinOptGrpFaceBase (disambiguates cIGZWinOptGrp::IsFlagSet from cGZWin::IsFlagSet)

// 0x95b544 -> 0x936a5c
bool cGZWinOptGrpFaceBase::IsFlagSet(uint32_t mask)
{
    return static_cast<const cGZWinOptGrp *>(this)->IsOptGrpFlagSet(mask);
}

// ---------------------------------------------------------------------------------------------------------
// Construction, destruction, and COM factory

// 0x95b2b2
cIGZWinOptGrp *__cdecl cGZWinOptGrp::Create()
{
    return new cGZWinOptGrp();
}

// 0x95b137
cGZWinOptGrp::cGZWinOptGrp()
    : mOptGrpFlags(kFlagMainCaption | kFlagItemCaption | kFlagOutline),
      mUnidentified100(0),
      mAutofillType(kAutofillAutomatic),
      mAutofillSize(kDefaultAutofillSize),
      mGutterX(4),
      mGutterY(4),
      mSelection(0),
      mBackImage(nullptr),
      mLabelFontId(0),
      mButtonFontId(0),
      mLabelFont(),
      mButtonFont(),
      mColors{kUnsetColor, kUnsetColor, kUnsetColor, kUnsetColor, kUnsetColor, 0, 0, 0, 0}
{
}

// 0x95b1d5 (deleting: slot 170, 0x95b213)
cGZWinOptGrp::~cGZWinOptGrp() noexcept
{
    cGZWinOptGrp::Teardown();
}

// ---------------------------------------------------------------------------------------------------------
// cIGZUnknown and cGZWin overrides

// 0x95b829 (thunk 0x95b861)
bool cGZWinOptGrp::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cIGZWinOptGrp::kIID) {
        if (!ppv) {
            return false;
        }
        *ppv = static_cast<cIGZWinOptGrp *>(this);
        AddRef();
        return true;
    }
    return cGZWin::QueryInterface(riid, ppv);
}

// 0x95b59e
bool cGZWinOptGrp::Activate()
{
    if (IsActivated()) {
        return true;
    }
    if (!EnsureButtonFont() || !EnsureLabelFont()) {
        return false;
    }
    if (IsOptGrpFlagSet(kFlagMainCaption) && !CreateCaptionLabel()) {
        return false;
    }
    if (mAutofillType == kAutofillAutomatic) {
        SizeToFit();
    } else {
        const int32_t height = GetHeight();
        const int32_t width = GetWidth();
        LayoutChildren(width, height);
    }
    return cGZWin::Activate();
}

// 0x95bcc3
bool cGZWinOptGrp::Teardown()
{
    Hide();
    if (mBackImage) {
        mBackImage->Release();
        mBackImage = nullptr;
    }
    SetLabelFont(nullptr);
    SetButtonFont(nullptr);
    cGZWin::Teardown();
    return true;
}

// 0x95b86c
void cGZWinOptGrp::SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    int32_t width = wrapint::Sub(right, left);
    if (width < 1) {
        width = 1;
    }
    int32_t height = wrapint::Sub(bottom, top);
    if (height < 1) {
        height = 1;
    }

    if (width != GetWidth() || height != GetHeight()) {
        if (mAutofillType == kAutofillAutomatic) {
            mAutofillSize = static_cast<uint32_t>(height);
        }
        int32_t limits[4] = {};
        if (GetSizeLimits(limits)) {
            if (width < limits[0]) {
                width = limits[0];
            }
            if (width > limits[2]) {
                width = limits[2];
            }
            if (height < limits[1]) {
                height = limits[1];
            }
            if (height > limits[3]) {
                height = limits[3];
            }
        }
    }

    cGZWin::SetArea(left, top, wrapint::Add(left, width), wrapint::Add(top, height));
    LayoutChildren(width, height);
}

// 0x95ba91
uint32_t cGZWinOptGrp::SetFlag(uint32_t mask, uint32_t value)
{
    const uint32_t result = cGZWin::SetFlag(mask, value);
    if (mask == kFlagEnabled) {
        // Original passes &value and SetChildEnabledCallback (0x95c06e) reads its low byte.
        VisitChildren(cIGZWinBtn::kIID, &SetChildEnabledCallback, &value);
        UpdateLabelColorFlags();
        ApplyLabelColors();
    }
    return result;
}

// 0x95b9d9
bool cGZWinOptGrp::SetCaption(const cIGZString *text)
{
    void *labelRaw = nullptr;
    if (GetChildInterface(kCaptionLabelId, cIGZWinText::kIID, &labelRaw)) {
        auto *const label = static_cast<cIGZWinText *>(labelRaw);
        label->SetCaption(text);
        label->Release();
    }
    return cGZWin::SetCaption(text);
}

// 0x95b2fb
bool cGZWinOptGrp::Draw()
{
    const cGZRect localRect{mLocalArea[0], mLocalArea[1], mLocalArea[2], mLocalArea[3]};
    if (mBackImage) {
        const auto *const imageRect = reinterpret_cast<const cGZRect *>(mBackImage->GetRect());
        mDrawContext->DrawTextureClipped(mBackImage, imageRect, &localRect, 0, 0);
    } else if (IsOptGrpFlagSet(kFlagDrawFill)) {
        mDrawContext->SetColor(GetBackgroundColor());
        mDrawContext->FillRect(&localRect);
    }

    if (IsOptGrpFlagSet(kFlagOutline)) {
        const int32_t left = mLocalArea[0];
        const int32_t top = mLocalArea[1];
        const int32_t right = wrapint::Sub(mLocalArea[2], 1);
        const int32_t bottom = wrapint::Sub(mLocalArea[3], 1);

        mDrawContext->SetColor(mColors[5]);
        mDrawContext->DrawLine(left, top, left, bottom);
        mDrawContext->SetColor(mColors[6]);
        mDrawContext->DrawLine(left, top, right, top);
        mDrawContext->SetColor(mColors[7]);
        mDrawContext->DrawLine(right, top, right, bottom);
        mDrawContext->SetColor(mColors[8]);
        mDrawContext->DrawLine(left, bottom, right, bottom);
    }
    return true;
}

// 0x937545 (folded)
bool cGZWinOptGrp::OnKeyDown(uint32_t key, uint32_t modifiers)
{
    return SendWindowMessage(FocusFallback(), WindowMessage::kKeyDown, key, modifiers, 0);
}

// 0x93755f (folded)
bool cGZWinOptGrp::OnKeyUp(uint32_t key, uint32_t modifiers)
{
    return SendWindowMessage(FocusFallback(), WindowMessage::kKeyUp, key, modifiers, 0);
}

// 0x95b2d9
bool cGZWinOptGrp::OnCommand(uint32_t commandId, uint32_t param)
{
    if (commandId == kCommandButtonClick) {
        SetInitialSelection(param);
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------------------------------------
// cIGZWinOptGrp methods

// 0x95c4d1 (thunk 0x95bbc8)
bool cGZWinOptGrp::SetFlag(uint32_t mask, bool on)
{
    if (on) {
        mOptGrpFlags |= mask;
    } else {
        mOptGrpFlags &= ~mask;
    }

    if (mask == kFlagMainCaption) {
        if (on) {
            CreateCaptionLabel();
        } else {
            DestroyWindow(GetChildWindowFromID(kCaptionLabelId));
        }
    } else if (mask == kFlagDrawFill || mask == kFlagOutline) {
        Invalidate();
    }
    return true;
}

// 0x95bb00
bool cGZWinOptGrp::SetGutters(int32_t x, int32_t y)
{
    mGutterX = static_cast<uint8_t>(x);
    mGutterY = static_cast<uint8_t>(y);
    SizeToFit();
    return true;
}

// 0x95b4e5
bool cGZWinOptGrp::GetGutters(int32_t *x, int32_t *y)
{
    *x = static_cast<int32_t>(mGutterX);
    *y = static_cast<int32_t>(mGutterY);
    return true;
}

// 0x95bb1b
bool cGZWinOptGrp::SetLabelFont(cIGZFont *font)
{
    mLabelFont = font;
    if (IsOptGrpFlagSet(kFlagMainCaption)) {
        void *labelRaw = nullptr;
        if (GetChildInterface(kCaptionLabelId, cIGZWinText::kIID, &labelRaw)) {
            auto *const label = static_cast<cIGZWinText *>(labelRaw);
            label->SetFontID(mLabelFontId);
            label->SizeToText(false, false);
            label->Release();
        }
    }
    UpdateLabelColorFlags();
    ApplyLabelColors();
    return true;
}

// 0x95b963
bool cGZWinOptGrp::SetButtonFont(cIGZFont *font)
{
    mButtonFont = font;
    VisitChildren(cIGZWinBtn::kIID, &SetChildFontCallback, mButtonFont.Get());
    UpdateButtonColorFlags();
    ApplyButtonColors();
    return true;
}

// 0x95b4fe
bool cGZWinOptGrp::GetLabelFontId(uint32_t *fontId)
{
    *fontId = mLabelFontId;
    return true;
}

// 0x95bb95
bool cGZWinOptGrp::SetLabelFontId(uint32_t fontId)
{
    mLabelFontId = fontId;
    auto *const ctrlMgr = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB());
    cIGZUnknown *const font = ctrlMgr->GetFont(fontId != 0 ? fontId : kFallbackFontId);
    SetLabelFont(static_cast<cIGZFont *>(font));
    return true;
}

// 0x95b453
bool cGZWinOptGrp::GetButtonFontId(uint32_t *fontId)
{
    *fontId = mButtonFontId;
    return true;
}

// 0x95b9a6
bool cGZWinOptGrp::SetButtonFontId(uint32_t fontId)
{
    mButtonFontId = fontId;
    auto *const ctrlMgr = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB());
    cIGZUnknown *const font = ctrlMgr->GetFont(fontId != 0 ? fontId : kFallbackFontId);
    SetButtonFont(static_cast<cIGZFont *>(font));
    return true;
}

// 0x95bad9
bool cGZWinOptGrp::SetColor(uint32_t index, uint32_t color)
{
    return SetColorRGBValue(index, ColorToRGB(color));
}

// 0x95b4b2
bool cGZWinOptGrp::GetColor(uint32_t index, uint32_t *native)
{
    // Original compares signed (int32_t)index < 9; unsigned avoids OOB read UB on negative indices (unreachable).
    if (index < kColorCount && mColors[index] != kUnsetColor) {
        *native = ColorFromRGB(mColors[index]);
        return true;
    }
    return false;
}

// 0x95b48e
bool cGZWinOptGrp::GetColorRGB(uint32_t index, uint32_t *rgb)
{
    // Original compares signed (int32_t)index < 9; unsigned avoids OOB read UB on negative indices (unreachable).
    if (index < kColorCount && mColors[index] != kUnsetColor) {
        *rgb = mColors[index];
        return true;
    }
    return false;
}

// 0x95b461
bool cGZWinOptGrp::GetColorRGBValue(uint32_t index, uint32_t *rgb)
{
    uint32_t value = 0xff000000; // mirrors original cRZColor default constructor
    if (GetColorRGB(index, &value)) {
        *rgb = value;
        return true;
    }
    return false;
}

// 0x95ba37
bool cGZWinOptGrp::SetColorRGB(uint32_t index, uint32_t rgb)
{
    // ORIGINAL-BUG: 0x95ba37 stores the colour before checking the index; index >= kColorCount writes past mColors
    // (preserved as the original does; indices 5..8 are the four outline colours).
    mColors[index] = rgb;
    if (index == 0 || index == 1) {
        UpdateLabelColorFlags();
        ApplyLabelColors();
        return true;
    }
    if (index == 2 || index == 3 || index == 4) {
        UpdateButtonColorFlags();
        ApplyButtonColors();
        return true;
    }
    return false;
}

// 0x95ba22
bool cGZWinOptGrp::SetColorRGBValue(uint32_t index, uint32_t rgb)
{
    return SetColorRGB(index, rgb);
}

// 0x95b269
bool cGZWinOptGrp::ResetColor(uint32_t index)
{
    cIGZFont *font = nullptr;
    if (index == 0 || index == 1) {
        font = mLabelFont.Get();
    } else if (index == 2 || index == 3 || index == 4) {
        font = mButtonFont.Get();
    } else {
        return false;
    }
    if (!font) {
        return false;
    }
    SetColor(index, font->GetColour());
    return true;
}

// 0x95bc1c
bool cGZWinOptGrp::SetInitialSelection(uint32_t index)
{
    void *prevRaw = nullptr;
    if (GetChildInterface(mSelection, cIGZWinBtn::kIID, &prevRaw)) {
        auto *const prevBtn = static_cast<cIGZWinBtn *>(prevRaw);
        prevBtn->SetStyle(cIGZWinBtn::kStyleOn, 0);
        prevBtn->Release();
    }

    void *nextRaw = nullptr;
    if (GetChildInterface(index, cIGZWinBtn::kIID, &nextRaw)) {
        mSelection = index;
        auto *const nextBtn = static_cast<cIGZWinBtn *>(nextRaw);
        nextBtn->SetStyle(cIGZWinBtn::kStyleOn, 1);
        nextBtn->Release();
        PostWindowMessage(FocusFallback(), WindowMessage::kCommand, kNotifySelectionChanged, GetID(), mSelection);
        return true;
    }
    return false;
}

// 0x95b61e
bool cGZWinOptGrp::AddOption(int32_t first, const cRZString *label, int32_t /*second*/, cIGZLegacyImage *image,
                             const int32_t *rect)
{
    const uint32_t optionId = static_cast<uint32_t>(first);
    if (optionId == 0 || GetChildWindowFromID(optionId) != nullptr || !EnsureButtonFont()) {
        return false;
    }

    ServiceQueryHolder holder;
    holder.QueryWithIdsC();
    bool added = false;
    if (auto *const ctrlMgr = static_cast<cIGZWinCtrlMgr *>(holder.mObject)) {
        void *btnRaw = nullptr;
        ctrlMgr->CreateControl(kControlTypeButton, cIGZWinBtn::kIID, &btnRaw);
        if (auto *const btn = static_cast<cIGZWinBtn *>(btnRaw)) {
            if (image) {
                btn->SetImage(4, image, rect);
            }
            btn->SetButtonID(optionId);
            btn->SetCaption(label);
            btn->SetFont(mButtonFont.Get());
            btn->SetStyle(cIGZWinBtn::kStyleCaption, IsOptGrpFlagSet(kFlagItemCaption) ? 1u : 0u);
            added = InsertChild(reinterpret_cast<ifaces::cIGZWin *>(btn->GetWindow()));
            ApplyButtonColors();
            const int32_t height = GetHeight();
            const int32_t width = GetWidth();
            LayoutChildren(width, height);
            Invalidate();
            btn->Release();
        }
    }
    holder.ReleaseObject();
    return added;
}

// 0x95b759
bool cGZWinOptGrp::RemoveOption(int32_t optionId)
{
    const uint32_t id = static_cast<uint32_t>(optionId);
    ifaces::cIGZWin *const child = GetChildWindowFromID(id);
    if (!IsWindowRegistered(child)) {
        return false;
    }
    DestroyWindow(child);
    if (mSelection == id) {
        mSelection = 0;
    }
    InvalidateParents();
    return true;
}

// 0x95b7a7
bool cGZWinOptGrp::MoveOption(int32_t first, int32_t x, int32_t y)
{
    ifaces::cIGZWin *const child = GetChildWindowFromID(static_cast<uint32_t>(first));
    if (!IsWindowRegistered(child)) {
        return false;
    }
    reinterpret_cast<cIGZWin *>(child)->MoveTo(x, y);
    return true;
}

// 0x95b7e8
bool cGZWinOptGrp::SetOptionSize(int32_t first, int32_t x, int32_t y)
{
    ifaces::cIGZWin *const child = GetChildWindowFromID(static_cast<uint32_t>(first));
    if (!IsWindowRegistered(child)) {
        return false;
    }
    reinterpret_cast<cIGZWin *>(child)->SetSize(x, y);
    return true;
}

// 0x95b526
bool cGZWinOptGrp::GetOption(int32_t first, cIGZWinOptionItem **option)
{
    void *raw = *option;
    const bool found = GetChildInterface(static_cast<uint32_t>(first), cIGZWinBtn::kIID, &raw);
    *option = static_cast<cIGZWinOptionItem *>(raw);
    return found;
}

// 0x95b93a
bool cGZWinOptGrp::SetBackImage(cIGZLegacyImage *image)
{
    if (image) {
        image->AddRef();
    }
    if (mBackImage) {
        mBackImage->Release();
    }
    mBackImage = image;
    return true;
}

// 0x95bbd3
bool cGZWinOptGrp::SetOutlineColors(uint32_t first, uint32_t second, uint32_t third, uint32_t fourth)
{
    SetColor(5, first);
    SetColor(6, second);
    SetColor(7, third);
    SetColor(8, fourth);
    Invalidate();
    return true;
}

// 0x95b54f
bool cGZWinOptGrp::GetOutlineColors(uint32_t *first, uint32_t *second, uint32_t *third, uint32_t *fourth)
{
    return GetColor(5, first) && GetColor(6, second) && GetColor(7, third) && GetColor(8, fourth);
}

// 0x95b235
bool cGZWinOptGrp::SizeToFit()
{
    int32_t limits[4] = {};
    if (GetSizeLimits(limits)) {
        SetSize(limits[0], limits[1]);
    }
    return true;
}

// 0x95b50c
bool cGZWinOptGrp::GetSizeLimits(int32_t *limits)
{
    if (mAutofillType == kAutofillAutomatic) {
        return ComputeAutomaticSizeLimits(limits);
    }
    return ComputeManualSizeLimits(limits);
}

// 0x95b920
void cGZWinOptGrp::SetAutofill(uint32_t type, uint32_t size)
{
    mAutofillType = type;
    mAutofillSize = static_cast<int32_t>(size) > 0 ? size : 1u;
}

// 0x95b43c
bool cGZWinOptGrp::GetAutofill(uint32_t *type, uint32_t *size)
{
    *type = mAutofillType;
    *size = mAutofillSize;
    return true;
}

// ---------------------------------------------------------------------------------------------------------
// Internal helpers and VisitChildren callbacks

// 0x95bd09
bool cGZWinOptGrp::EnsureButtonFont()
{
    if (mButtonFont) {
        return true;
    }

    ServiceQueryHolder holder;
    holder.QueryWithIdsC();
    bool ok = false;
    if (auto *const ctrlMgr = static_cast<cIGZWinCtrlMgr *>(holder.mObject)) {
        cIGZUnknown *fontRaw = ctrlMgr->GetFont(kPrimaryFontId);
        if (!fontRaw) {
            fontRaw = ctrlMgr->GetFont(kFallbackFontId);
        }
        if (fontRaw) {
            auto *const font = static_cast<cIGZFont *>(fontRaw);
            const uint32_t rgb = ColorToRGB(font->GetColour());
            if (mColors[2] == kUnsetColor) {
                mColors[2] = rgb;
            }
            if (mColors[3] == kUnsetColor) {
                mColors[3] = rgb;
            }
            if (mColors[4] == kUnsetColor) {
                mColors[4] = rgb;
            }
            SetButtonFont(font);
            ok = static_cast<bool>(mButtonFont);
        }
    }
    holder.ReleaseObject();
    return ok;
}

// 0x95bdcf
bool cGZWinOptGrp::EnsureLabelFont()
{
    if (mLabelFont) {
        return true;
    }

    ServiceQueryHolder holder;
    holder.QueryWithIdsC();
    bool ok = false;
    if (auto *const ctrlMgr = static_cast<cIGZWinCtrlMgr *>(holder.mObject)) {
        cIGZUnknown *fontRaw = ctrlMgr->GetFont(kPrimaryFontId);
        if (!fontRaw) {
            fontRaw = ctrlMgr->GetFont(kFallbackFontId);
        }
        if (fontRaw) {
            auto *const font = static_cast<cIGZFont *>(fontRaw);
            const uint32_t rgb = ColorToRGB(font->GetColour());
            if (mColors[0] == kUnsetColor) {
                mColors[0] = rgb;
            }
            if (mColors[1] == kUnsetColor) {
                mColors[1] = rgb;
            }
            SetLabelFont(font);
            ok = static_cast<bool>(mLabelFont);
        }
    }
    holder.ReleaseObject();
    return ok;
}

// 0x95be7e
bool cGZWinOptGrp::CreateCaptionLabel()
{
    if (HasChildWithID(kCaptionLabelId)) {
        return true;
    }
    if (!EnsureLabelFont()) {
        return false;
    }

    ServiceQueryHolder holder;
    holder.QueryWithIdsC();
    bool added = false;
    if (auto *const ctrlMgr = static_cast<cIGZWinCtrlMgr *>(holder.mObject)) {
        void *textRaw = nullptr;
        if (ctrlMgr->CreateControl(kControlTypeText, cIGZWinText::kIID, &textRaw)) {
            auto *const text = static_cast<cIGZWinText *>(textRaw);
            text->GetWindow()->SetID(kCaptionLabelId);
            text->SetCaption(GetCaption());
            text->SetFont(mLabelFont.Get());
            text->SetStyle(cIGZWinText::kStyleWrap, false);
            text->SetFill(false);
            text->SizeToText(false, false);
            added = InsertChild(reinterpret_cast<ifaces::cIGZWin *>(text->GetWindow()));
            text->Release();
        }
        UpdateLabelColorFlags();
        ApplyLabelColors();
    }
    holder.ReleaseObject();
    return added;
}

// 0x95c08e
bool cGZWinOptGrp::ComputeAutomaticSizeLimits(int32_t *limits)
{
    int32_t startY = static_cast<int32_t>(mGutterY);
    const int32_t maxColBottom = wrapint::Sub(static_cast<int32_t>(mAutofillSize), static_cast<int32_t>(mGutterY));
    limits[0] = static_cast<int32_t>(mGutterX);
    limits[1] = static_cast<int32_t>(mGutterY);
    limits[2] = 0xffff;
    limits[3] = 0xffff;

    if (IsOptGrpFlagSet(kFlagMainCaption)) {
        void *labelRaw = nullptr;
        if (GetChildInterface(kCaptionLabelId, cIGZWinText::kIID, &labelRaw)) {
            auto *const label = static_cast<cIGZWinText *>(labelRaw);
            label->SizeToText(false, false);
            const int32_t labelWidth =
                wrapint::Add(static_cast<int32_t>(mGutterX), label->GetWindow()->GetWidth());
            if (labelWidth > limits[0]) {
                limits[0] = labelWidth;
            }
            // Original calls label->GetWindow()->GetHeight() twice (0x95c149 and 0x95c15f).
            const int32_t labelHeight1 = label->GetWindow()->GetHeight();
            limits[1] = wrapint::Add(limits[1], labelHeight1);
            const int32_t labelHeight2 = label->GetWindow()->GetHeight();
            startY = wrapint::Add(startY, wrapint::Add(static_cast<int32_t>(mGutterY), labelHeight2));
            label->Release();
        }
    }

    int32_t colX = static_cast<int32_t>(mGutterX);
    int32_t curY = startY;
    int32_t colWidth = 0;

    ChildList *const locked = LockChildren();
    for (auto it = locked->windows.rbegin(); it != locked->windows.rend(); ++it) {
        auto *const child = reinterpret_cast<cIGZWin *>(*it);
        void *btnRaw = nullptr;
        if (child->QueryInterface(cIGZWinBtn::kIID, &btnRaw)) {
            auto *const btn = static_cast<cIGZWinBtn *>(btnRaw);
            const int32_t bw = btn->GetWindow()->GetWidth();
            if (bw > colWidth) {
                colWidth = bw;
            }
            const int32_t bh1 = btn->GetWindow()->GetHeight();
            if (wrapint::Add(curY, bh1) > maxColBottom) {
                colX = wrapint::Add(colX, wrapint::Add(static_cast<int32_t>(mGutterX), colWidth));
                colWidth = bw;
                curY = startY;
            }
            const int32_t bh2 = btn->GetWindow()->GetHeight();
            curY = wrapint::Add(curY, bh2);
            const int32_t rightEdge = wrapint::Add(colX, colWidth);
            if (rightEdge > limits[0]) {
                limits[0] = rightEdge;
            }
            if (curY > limits[1]) {
                limits[1] = curY;
            }
            // ORIGINAL-BUG: 0x95c249 calls Release() on the child window pointer from the list instead of the queried
            // cIGZWinBtn interface pointer (equivalent on cGZWinBtn where both faces share cGZWin::Release).
            child->Release();
        }
    }
    UnlockChildren(locked);

    limits[0] = wrapint::Add(limits[0], static_cast<int32_t>(mGutterX));
    limits[1] = wrapint::Add(limits[1], static_cast<int32_t>(mGutterY));
    return true;
}

// 0x95c298
bool cGZWinOptGrp::ComputeManualSizeLimits(int32_t *limits)
{
    limits[0] = 0;
    limits[1] = 0;
    limits[2] = 0xffff;
    limits[3] = 0xffff;

    ChildList *const locked = LockChildren();
    for (ifaces::cIGZWin *childRaw : locked->windows) {
        auto *const child = reinterpret_cast<cIGZWin *>(childRaw);
        if (child->GetRight() > limits[0]) {
            limits[0] = child->GetRight();
        }
        if (child->GetBottom() > limits[1]) {
            limits[1] = child->GetBottom();
        }
    }
    limits[0] = wrapint::Add(limits[0], static_cast<int32_t>(mGutterX));
    limits[1] = wrapint::Add(limits[1], static_cast<int32_t>(mGutterY));
    UnlockChildren(locked);
    return true;
}

// 0x95c34c
bool cGZWinOptGrp::LayoutChildren(int32_t /*width*/, int32_t height)
{
    int32_t curY = static_cast<int32_t>(mGutterY);
    int32_t startY = curY;
    int32_t colWidth = 0;

    if (IsOptGrpFlagSet(kFlagMainCaption)) {
        void *labelRaw = nullptr;
        GetChildInterface(kCaptionLabelId, cIGZWinText::kIID, &labelRaw);
        if (auto *const label = static_cast<cIGZWinText *>(labelRaw)) {
            label->SizeToText(false, false);
            label->GetWindow()->MoveTo(static_cast<int32_t>(mGutterX), static_cast<int32_t>(mGutterY));
            const int32_t labelHeight = label->GetWindow()->GetHeight();
            curY = wrapint::Add(curY, wrapint::Add(static_cast<int32_t>(mGutterY), labelHeight));
            startY = curY;
            label->Release();
        }
    }

    if (mAutofillType != kAutofillManual) {
        int32_t colX = static_cast<int32_t>(mGutterX);
        const int32_t maxColBottom = wrapint::Sub(height, static_cast<int32_t>(mGutterY));
        ChildList *const locked = LockChildren();
        for (auto it = locked->windows.rbegin(); it != locked->windows.rend(); ++it) {
            auto *const child = reinterpret_cast<cIGZWin *>(*it);
            void *btnRaw = nullptr;
            if (child->QueryInterface(cIGZWinBtn::kIID, &btnRaw)) {
                auto *const btn = static_cast<cIGZWinBtn *>(btnRaw);
                cIGZWin *const btnWin = btn->GetWindow();
                if (wrapint::Add(curY, btnWin->GetHeight()) > maxColBottom) {
                    colX = wrapint::Add(colX, wrapint::Add(static_cast<int32_t>(mGutterX), colWidth));
                    curY = startY;
                }
                const int32_t bw = btnWin->GetWidth();
                if (bw > colWidth) {
                    colWidth = bw;
                }
                btnWin->MoveTo(colX, curY);
                curY = wrapint::Add(curY, btnWin->GetHeight());
                btn->Release();
            }
        }
        UnlockChildren(locked);
    }
    return true;
}

// 0x95c53b
void cGZWinOptGrp::ApplyButtonColors()
{
    Invalidate();
    VisitChildren(cIGZWinBtn::kIID, &ApplyButtonColorsCallback, mColors);
}

// 0x95c563
bool cGZWinOptGrp::UpdateButtonColorFlags()
{
    if (!mButtonFont) {
        return false;
    }
    const uint32_t fontRgb = ColorToRGB(mButtonFont->GetColour());
    cGZWinOptGrp::SetFlag(kFlagCustomButtonNormalColor, mColors[2] != fontRgb);
    cGZWinOptGrp::SetFlag(kFlagCustomButtonHilitedColor, mColors[3] != fontRgb);
    cGZWinOptGrp::SetFlag(kFlagCustomButtonDisabledColor, mColors[4] != fontRgb);
    return true;
}

// 0x95c5d7
bool cGZWinOptGrp::UpdateLabelColorFlags()
{
    if (IsOptGrpFlagSet(kFlagMainCaption)) {
        if (!mLabelFont) {
            return false;
        }
        const uint32_t fontRgb = ColorToRGB(mLabelFont->GetColour());
        cGZWinOptGrp::SetFlag(kFlagCustomLabelNormalColor, mColors[0] != fontRgb);
        cGZWinOptGrp::SetFlag(kFlagCustomLabelDisabledColor, mColors[1] != fontRgb);
    }
    return true;
}

// 0x95c63d
bool cGZWinOptGrp::ApplyLabelColors()
{
    if (!IsOptGrpFlagSet(kFlagMainCaption)) {
        return true;
    }
    void *labelRaw = nullptr;
    if (!GetChildInterface(kCaptionLabelId, cIGZWinText::kIID, &labelRaw)) {
        return false;
    }
    auto *const label = static_cast<cIGZWinText *>(labelRaw);
    if (static_cast<cGZWin *>(this)->IsFlagSet(kFlagEnabled)) {
        if (IsOptGrpFlagSet(kFlagCustomLabelNormalColor)) {
            label->SetColorRGB(0, mColors[0]);
        }
    } else if (IsOptGrpFlagSet(kFlagCustomLabelDisabledColor)) {
        label->SetColorRGB(0, mColors[1]);
    }
    label->Release();
    Invalidate();
    return true;
}

// 0x95bf81
bool __cdecl cGZWinOptGrp::ApplyButtonColorsCallback(cIGZWin *parent, uint32_t /*childId*/, void *face,
                                                     void *userData)
{
    void *optGrpRaw = nullptr;
    if (!parent->QueryInterface(cIGZWinOptGrp::kIID, &optGrpRaw)) {
        return false;
    }
    auto *const optGrp = static_cast<cIGZWinOptGrp *>(optGrpRaw);
    auto *const btn = static_cast<cIGZWinBtn *>(face);
    const auto *const colors = static_cast<const uint32_t *>(userData);

    if (optGrp->IsFlagSet(kFlagCustomButtonNormalColor)) {
        btn->SetColor(0, static_cast<int32_t>(colors[2]));
        btn->SetColor(1, static_cast<int32_t>(colors[2]));
    } else {
        btn->ResetColor(0);
        btn->ResetColor(1);
    }
    if (optGrp->IsFlagSet(kFlagCustomButtonHilitedColor)) {
        btn->SetColor(2, static_cast<int32_t>(colors[3]));
        btn->SetColor(3, static_cast<int32_t>(colors[3]));
    } else {
        btn->ResetColor(2);
        btn->ResetColor(3);
    }
    if (optGrp->IsFlagSet(kFlagCustomButtonDisabledColor)) {
        btn->SetColor(4, static_cast<int32_t>(colors[4]));
        btn->SetColor(5, static_cast<int32_t>(colors[4]));
    } else {
        btn->ResetColor(4);
        btn->ResetColor(5);
    }
    optGrp->Release();
    return true;
}

// 0x95c060
bool __cdecl cGZWinOptGrp::SetChildFontCallback(cIGZWin * /*parent*/, uint32_t /*childId*/, void *face,
                                                void *userData)
{
    auto *const btn = static_cast<cIGZWinBtn *>(face);
    return btn->SetFont(static_cast<cIGZFont *>(userData));
}

// 0x95c06e
bool __cdecl cGZWinOptGrp::SetChildEnabledCallback(cIGZWin * /*parent*/, uint32_t /*childId*/, void *face,
                                                   void *userData)
{
    auto *const btn = static_cast<cIGZWinBtn *>(face);
    // Original reads a single byte from userData (movzx ecx, byte ptr [ecx] at 0x95c07d).
    const uint32_t enabled = *static_cast<const uint8_t *>(userData);
    btn->GetWindow()->SetFlag(kFlagEnabled, enabled);
    return true;
}
