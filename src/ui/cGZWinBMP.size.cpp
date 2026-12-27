#include "ui/cGZWinBMP.h"

#include "gz/WrapInt.h"
#include "gz/cGZDrawContext.h"
#include "ifaces/cIGZWin.h"
#include "ui/GZWinHelpers.h"

#include <new>

#pragma comment(linker, "/alternatename:_ts2_cGZWinBMP_vftable=??_7cGZWinBMP@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinBMP_face_vftable=??_7cGZWinBMP@@6BcGZWinBMPFaceBase@@@")
#pragma comment(linker, "/alternatename:_cGZWinBMP_Constructor=??0cGZWinBMP@@QAE@XZ")

namespace {

constexpr uint32_t kIID_cIGZUnknown = 0x00000001u;
constexpr uint32_t kIID_cIGZWin = 0x22ba0121u;
constexpr uint32_t kIID_cIGZMessageTarget = 0xe98b2f57u;
constexpr uint32_t kWinFlagUseTagTint = 0x8u;

} // namespace

// ---------------------------------------------------------------------------------------------------------
// cGZWinBMPFaceBase (disambiguates cIGZWinBitmap::IsFlagSet from cGZWin::IsFlagSet)

// 0x9377ae (folded)
bool cGZWinBMPFaceBase::IsFlagSet(uint32_t mask)
{
    return static_cast<const cGZWinBMP *>(this)->IsBitmapFlagSet(mask);
}

// ---------------------------------------------------------------------------------------------------------
// Construction, destruction, and COM factory

// 0x92f6fd
cGZWinBMP *__cdecl cGZWinBMP::Create()
{
    return new cGZWinBMP();
}

// 0x93741a
cGZWinBMP::cGZWinBMP()
    : mImage(nullptr),
      mAlphaEnabled(false),
      mAlpha(0.5f),
      mImageRect{0, 0, 0, 0},
      mBitmapFlags(kFlagTransparentBack | kFlagImageRect)
{
}

// 0x937470 (deleting: slot 170, 0x937490)
cGZWinBMP::~cGZWinBMP() noexcept
{
    cGZWinBMP::Teardown();
}

// ---------------------------------------------------------------------------------------------------------
// cIGZUnknown and cGZWin overrides

// 0x937837 (thunk 0x937865)
bool cGZWinBMP::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cIGZWinBitmap::kIID) {
        *ppv = static_cast<cIGZWinBitmap *>(this);
        AddRef();
        return true;
    }
    if (riid == kIID_cIGZUnknown || riid == kIID_cIGZWin || riid == kIID_cIGZMessageTarget) {
        *ppv = static_cast<cGZWin *>(this);
        AddRef();
        return true;
    }
    return false;
}

// 0x9374b2
bool cGZWinBMP::DoMessage(cGZMessage *message)
{
    auto *const winMsg = reinterpret_cast<WindowMessage *>(message);
    if (CallMessageHooks(winMsg)) {
        return true;
    }
    const uint32_t type = winMsg->id;
    if (type == WindowMessage::kTick || type == WindowMessage::kKeyDown || type == WindowMessage::kKeyUp) {
        return cGZWin::DoMessage(message);
    }
    if (type == WindowMessage::kMouseDown || type == WindowMessage::kMouseMove || type == WindowMessage::kMouseUp) {
        cGZWin::DoMessage(message);
    }
    if (static_cast<cIGZWinBitmap *>(this)->IsFlagSet(kFlagNotify) && mParent != nullptr) {
        if (type - WindowMessage::kMouseDown < 8u) {
            winMsg->param1 = wrapint::Add(winMsg->param1, GetLeft());
            winMsg->param2 = wrapint::Add(winMsg->param2, GetTop());
        }
        return mParent->DoMessage(message);
    }
    return false;
}

// 0x9377bb
bool cGZWinBMP::Activate()
{
    if (IsActivated()) {
        return true;
    }
    const int32_t height = GetHeight();
    const int32_t width = GetWidth();
    const int32_t bounds[4] = {0, 0, width, height};
    ClampImageRectToBounds(bounds);
    return cGZWin::Activate();
}

// 0x9379de
bool cGZWinBMP::Teardown()
{
    if (mImage != nullptr) {
        mImage->Release();
        mImage = nullptr;
    }
    return cGZWin::Teardown();
}

// 0x93780c
bool cGZWinBMP::ContainsScreenPoint(int32_t x, int32_t y)
{
    if (static_cast<cIGZWinBitmap *>(this)->IsFlagSet(kStyleClickThrough)) {
        return false;
    }
    return cGZWin::ContainsScreenPoint(x, y);
}

// 0x9375f7
bool cGZWinBMP::Draw()
{
    const cGZRect localRect{mLocalArea[0], mLocalArea[1], mLocalArea[2], mLocalArea[3]};
    if (!IsBitmapFlagSet(kFlagTransparentBack)) {
        mDrawContext->SetColor(GetBackgroundColor());
        mDrawContext->FillRect(&localRect);
    }
    if (mImage != nullptr) {
        auto *const bmpFace = static_cast<cIGZWinBitmap *>(this);
        cGZRect srcRect{};
        if (bmpFace->IsFlagSet(kFlagImageRect) || bmpFace->IsFlagSet(kFlagOffsetImageRect)) {
            srcRect = mImageRect;
        } else {
            const int32_t *const rect = mImage->GetRect();
            srcRect = {rect[0], rect[1], rect[2], rect[3]};
        }

        if (bmpFace->IsFlagSet(kFlagEdgeImage)) {
            srcRect.right /= 3;
            srcRect.bottom /= 3;
            GZWinDraw9SliceImage(mDrawContext, mImage, &srcRect, &localRect, true);
        } else {
            cGZRect destRect{
                mLocalArea[0],
                mLocalArea[1],
                wrapint::Add(wrapint::Sub(mLocalArea[0], srcRect.left), srcRect.right),
                wrapint::Add(wrapint::Sub(mLocalArea[1], srcRect.top), srcRect.bottom),
            };
            if (bmpFace->IsFlagSet(kFlagOffsetImageRect)) {
                destRect.left = wrapint::Add(destRect.left, srcRect.left);
                destRect.right = wrapint::Add(destRect.right, srcRect.left);
                destRect.top = wrapint::Add(destRect.top, srcRect.top);
                destRect.bottom = wrapint::Add(destRect.bottom, srcRect.top);
            }
            uint32_t tint = 0xffffffffu;
            if (cGZWin::IsFlagSet(kWinFlagUseTagTint)) {
                tint = 0xff000000u;
                GetTag(&tint);
            }
            mDrawContext->SetColor(tint);
            mDrawContext->DrawTextureStretched(mImage, &srcRect, &destRect);
        }
    }
    return true;
}

// 0x937545 (folded)
bool cGZWinBMP::OnKeyDown(uint32_t key, uint32_t modifiers)
{
    return SendWindowMessage(FocusFallback(), WindowMessage::kKeyDown, key, modifiers, 0);
}

// 0x93755f (folded)
bool cGZWinBMP::OnKeyUp(uint32_t key, uint32_t modifiers)
{
    return SendWindowMessage(FocusFallback(), WindowMessage::kKeyUp, key, modifiers, 0);
}

// 0x937579
bool cGZWinBMP::OnMouseDown(int32_t x, int32_t y, uint32_t /*keys*/)
{
    return SendWindowMessage(FocusFallback(), kNotifyMouseDown, static_cast<uint32_t>(x), static_cast<uint32_t>(y),
                             GetID());
}

// 0x9375cd
bool cGZWinBMP::OnMouseUp(int32_t x, int32_t y, uint32_t /*keys*/)
{
    return SendWindowMessage(FocusFallback(), kNotifyMouseUp, static_cast<uint32_t>(x), static_cast<uint32_t>(y),
                             GetID());
}

// 0x9375a3
bool cGZWinBMP::OnMouseMove(int32_t x, int32_t y, uint32_t /*keys*/)
{
    return SendWindowMessage(FocusFallback(), kNotifyMouseMove, static_cast<uint32_t>(x), static_cast<uint32_t>(y),
                             GetID());
}

// ---------------------------------------------------------------------------------------------------------
// cIGZWinBitmap (face at +0xf8) and helper

// 0x937898
void cGZWinBMP::SetImage(cIGZLegacyImage *image)
{
    if (image == mImage) {
        return;
    }
    if (image != nullptr) {
        image->AddRef();
    }
    if (mImage != nullptr) {
        mImage->Release();
    }
    mImage = image;
    ClampImageRectToBounds(GetAreaPtr());
    Invalidate();
}

// 0x93779e
bool cGZWinBMP::GetImage(uint32_t riid, void **ppv)
{
    if (mImage != nullptr) {
        return mImage->QueryInterface(riid, ppv);
    }
    return false;
}

// 0x937870
void cGZWinBMP::SetAlpha(bool enabled, float alpha)
{
    mAlphaEnabled = enabled;
    mAlpha = alpha;
    Invalidate();
}

// 0x937789
void cGZWinBMP::GetAlpha(bool *enabled, float *alpha)
{
    *enabled = mAlphaEnabled;
    *alpha = mAlpha;
}

// 0x9378e6
void cGZWinBMP::SetImageRect(const int32_t *rect)
{
    mImageRect = {rect[0], rect[1], rect[2], rect[3]};
    if (mImage != nullptr) {
        if (mImageRect.left < 0) {
            mImageRect.left = 0;
        }
        if (mImageRect.top < 0) {
            mImageRect.top = 0;
        }
        if (mImage->GetWidth() < mImageRect.right) {
            mImageRect.right = mImage->GetWidth();
        }
        if (mImage->GetHeight() < mImageRect.bottom) {
            mImageRect.bottom = mImage->GetHeight();
        }
    }
}

// 0x5c29ad (folded)
void cGZWinBMP::GetImageRect(int32_t *rect)
{
    rect[0] = mImageRect.left;
    rect[1] = mImageRect.top;
    rect[2] = mImageRect.right;
    rect[3] = mImageRect.bottom;
}

// 0x9379c0
void cGZWinBMP::SetFlag(uint32_t mask, bool on)
{
    if (on) {
        mBitmapFlags |= mask;
    } else {
        mBitmapFlags &= ~mask;
    }
}

// 0x937942
void cGZWinBMP::ClampImageRectToBounds(const int32_t *bounds)
{
    mImageRect.left = 0;
    mImageRect.top = 0;
    mImageRect.right = wrapint::Sub(bounds[2], bounds[0]);
    mImageRect.bottom = wrapint::Sub(bounds[3], bounds[1]);
    if (mImage != nullptr) {
        if (mImage->GetWidth() < mImageRect.right) {
            mImageRect.right = mImage->GetWidth();
        }
        if (mImage->GetHeight() < mImageRect.bottom) {
            mImageRect.bottom = mImage->GetHeight();
        }
    }
}

// ---------------------------------------------------------------------------------------------------------
// Hook adapters (for unreplaced subclasses cTSWinBMP / cTSWinAnimatedBMP)

cGZWinBMP *__fastcall cGZWinBMPAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cGZWinBMP();
}

void __fastcall cGZWinBMPAdapters::Destruct(cGZWinBMP *self, void *)
{
    self->cGZWinBMP::~cGZWinBMP();
}

cGZWinBMP *__fastcall cGZWinBMPAdapters::DeletingDestructor(cGZWinBMP *self, void *, uint32_t flags)
{
    self->cGZWinBMP::~cGZWinBMP();
    if (flags & 1u) {
        ::operator delete(self, sizeof(cGZWinBMP));
    }
    return self;
}

bool __fastcall cGZWinBMPAdapters::QueryInterface(cGZWinBMP *self, void *, uint32_t riid, void **ppv)
{
    return self->cGZWinBMP::QueryInterface(riid, ppv);
}

bool __fastcall cGZWinBMPAdapters::DoMessage(cGZWinBMP *self, void *, cGZMessage *message)
{
    return self->cGZWinBMP::DoMessage(message);
}

bool __fastcall cGZWinBMPAdapters::Activate(cGZWinBMP *self, void *)
{
    return self->cGZWinBMP::Activate();
}

bool __fastcall cGZWinBMPAdapters::Teardown(cGZWinBMP *self, void *)
{
    return self->cGZWinBMP::Teardown();
}

bool __fastcall cGZWinBMPAdapters::ContainsScreenPoint(cGZWinBMP *self, void *, int32_t x, int32_t y)
{
    return self->cGZWinBMP::ContainsScreenPoint(x, y);
}

bool __fastcall cGZWinBMPAdapters::Draw(cGZWinBMP *self, void *)
{
    return self->cGZWinBMP::Draw();
}

bool __fastcall cGZWinBMPAdapters::OnMouseDown(cGZWinBMP *self, void *, int32_t x, int32_t y, uint32_t keys)
{
    return self->cGZWinBMP::OnMouseDown(x, y, keys);
}

bool __fastcall cGZWinBMPAdapters::OnMouseUp(cGZWinBMP *self, void *, int32_t x, int32_t y, uint32_t keys)
{
    return self->cGZWinBMP::OnMouseUp(x, y, keys);
}

bool __fastcall cGZWinBMPAdapters::OnMouseMove(cGZWinBMP *self, void *, int32_t x, int32_t y, uint32_t keys)
{
    return self->cGZWinBMP::OnMouseMove(x, y, keys);
}

void __fastcall cGZWinBMPAdapters::ClampImageRectToBounds(cGZWinBMP *self, void *, const int32_t *bounds)
{
    self->ClampImageRectToBounds(bounds);
}

void __fastcall cGZWinBMPAdapters::SetImage(cGZWinBMPFaceBase *face, void *, cIGZLegacyImage *image)
{
    static_cast<cGZWinBMP *>(face)->cGZWinBMP::SetImage(image);
}

bool __fastcall cGZWinBMPAdapters::GetImage(cGZWinBMPFaceBase *face, void *, uint32_t riid, void **ppv)
{
    return static_cast<cGZWinBMP *>(face)->cGZWinBMP::GetImage(riid, ppv);
}

void __fastcall cGZWinBMPAdapters::SetAlpha(cGZWinBMPFaceBase *face, void *, bool enabled, float alpha)
{
    static_cast<cGZWinBMP *>(face)->cGZWinBMP::SetAlpha(enabled, alpha);
}

void __fastcall cGZWinBMPAdapters::GetAlpha(cGZWinBMPFaceBase *face, void *, bool *enabled, float *alpha)
{
    static_cast<cGZWinBMP *>(face)->cGZWinBMP::GetAlpha(enabled, alpha);
}

void __fastcall cGZWinBMPAdapters::SetImageRect(cGZWinBMPFaceBase *face, void *, const int32_t *rect)
{
    static_cast<cGZWinBMP *>(face)->cGZWinBMP::SetImageRect(rect);
}

void __fastcall cGZWinBMPAdapters::SetFlag(cGZWinBMPFaceBase *face, void *, uint32_t mask, bool on)
{
    static_cast<cGZWinBMP *>(face)->cGZWinBMP::SetFlag(mask, on);
}
