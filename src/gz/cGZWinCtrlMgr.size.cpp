// cGZWinCtrlMgr (lane KO): the whole class in the standalone shape (src/gz/cGZWinCtrlMgr.h). Built for size in the game.
#include "gz/cGZWinCtrlMgr.h"

#include "game/vtable.h"
#include "gz/cGZGraphicSystem.h"
#include "gz/cGZLegacyHandlers.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZString.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cIGZWin.h"
#include "rz/Singleton_20ddfb.h" // RZFramework, ScopedRef
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/cRZString.h"
#include "ui/cGZWinBMP.h"
#include "ui/cGZWinBtn.h"
#include "ui/cGZWinGen.h"
#include "ui/cGZWinLineInput.h"
#include "ui/cGZWinListBox.h"
#include "ui/cGZWinOptGrp.h"
#include "ui/cGZWinScrollbar.h"
#include "ui/cGZWinSlider.h"
#include "ui/cGZWinSpinner.h"
#include "ui/cGZWinText.h"
#include "ui/cGZWinTextEdit.h"

#include <new>

namespace {

// The class object `classId` queried for `iid` from the COM object. Its result is a 32-bit word (gz/cIGZCOM.h); the
// creators here test its low byte.
bool GetClassObject(uint32_t classId, uint32_t iid, cIGZUnknown **out)
{
    void *raw = nullptr;
    const bool ok = static_cast<uint8_t>(GZCOM()->GetClassObject(classId, iid, &raw)) != 0;
    *out = static_cast<cIGZUnknown *>(raw);
    return ok;
}

cIGZUnknown *NewButton()
{
    cGZWinBtn *button = new cGZWinBtn;
    button->AddRef();
    return static_cast<cIGZWinBtn *>(button);
}

cIGZUnknown *NewWindow()
{
    cIGZWinGen *window = new cGZWinGen;
    window->AddRef();
    return window;
}

// The service `id` from the framework into `ref` (0x7ae7f4 / 0x212e8c).
void QueryService(ScopedRef &ref, uint32_t id, uint32_t iid)
{
    ref.mObject = nullptr;
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(id, iid, &ref.mObject);
}

// Set: the new object counted, the old one released and erased, the new one inserted (through a counted pair).
void SetEntry(cGZWinCtrlMgr::ObjectTable &table, uint32_t id, cIGZUnknown *entry)
{
    if (entry) entry->AddRef();
    const auto it = table.find(id);
    if (it != table.end()) {
        if (it->second) it->second->Release();
        table.erase(it);
    }
    if (entry) {
        entry->AddRef();
        table.insert({id, entry});
        entry->Release();
    }
}

cIGZUnknown *GetEntry(const cGZWinCtrlMgr::ObjectTable &table, uint32_t id)
{
    const auto it = table.find(id);
    return it == table.end() ? nullptr : it->second;
}

void ReleaseAll(cGZWinCtrlMgr::ObjectTable &table)
{
    for (const auto &entry : table)
        if (entry.second) entry.second->Release();
    table.clear();
}

// The control type ids CreateDefaultControl knows.
enum : uint32_t {
    kTypeScrollbarH = 0x28963e2c,
    kTypeClass598 = 0x28963e36,
    kTypeLineInput = 0x48963e28,
    kTypeScrollbarV = 0x48963e30,
    kTypeText = 0x48963e33,
    kTypeButtonKind3 = 0x68963e21,
    kTypeSizedClass231a = 0x68963e45,
    kTypeButtonA = 0x68963e48,
    kTypeButtonKind2 = 0x88963e15,
    kTypeWindow = 0x88963e39,
    kTypeButtonB = 0xa8963e4b,
    kTypeButtonImage2 = 0xc8963e1d,
    kTypeOptionGroup = 0xc8963e3c,
    kTypeButtonImage3 = 0xe8963e24,
    kTypeClass231a = 0xe8963e41,
    kTypeBitmap = 0xe8963e4d,
};

// Standard RGB palette values registered by Init().
constexpr uint32_t kRgbBlack = 0x000000u;
constexpr uint32_t kRgbDarkRed = 0x800000u;
constexpr uint32_t kRgbDarkGreen = 0x008000u;
constexpr uint32_t kRgbOlive = 0x808040u;
constexpr uint32_t kRgbDarkBlue = 0x000080u;
constexpr uint32_t kRgbPurple = 0x800080u;
constexpr uint32_t kRgbTeal = 0x008080u;
constexpr uint32_t kRgbGray = 0x808080u;
constexpr uint32_t kRgbLightGray = 0xc0c0c0u;
constexpr uint32_t kRgbRed = 0xff0000u;
constexpr uint32_t kRgbGreen = 0x00ff00u;
constexpr uint32_t kRgbYellow = 0xffff00u;
constexpr uint32_t kRgbBlue = 0x0000ffu;
constexpr uint32_t kRgbCyan = 0x00ffffu;
constexpr uint32_t kRgbWhite = 0xffffffu;
constexpr uint32_t kRgbDarkGray = 0x404040u;
constexpr uint32_t kRgbMediumGray = 0xa0a0a0u;

void SetStandardColor(cGZWinCtrlMgr *mgr, uint32_t id, uint32_t rgb)
{
    mgr->SetColor(id, static_cast<uint8_t>(rgb >> 16), static_cast<uint8_t>(rgb >> 8), static_cast<uint8_t>(rgb));
}

} // namespace

cGZWinCtrlMgr::cGZWinCtrlMgr()
    : rz::cRZSystemService(kServiceId, kPriority), mInitialized(false), mDoubleClickTime(kDefaultDoubleClickTime)
{
}

cGZWinCtrlMgr::~cGZWinCtrlMgr() noexcept { cGZWinCtrlMgr::Shutdown(); }

cIGZSystemService *__cdecl cGZWinCtrlMgr::Create() { return new cGZWinCtrlMgr; }

bool cGZWinCtrlMgr::QueryInterface(uint32_t riid, void **out)
{
    if (riid == cIGZWinCtrlMgr::kIid) {
        *out = static_cast<cIGZWinCtrlMgr *>(this);
        AddRef();
        return true;
    }
    return rz::cRZSystemService::QueryInterface(riid, out);
}

bool cGZWinCtrlMgr::Init()
{
    if (mInitialized) return true;
    mInitialized = true;
    ScopedRef colorService, soundManager;
    QueryService(colorService, kColorServiceId, kColorServiceIid);
    mColorService = WinCtrlRef(static_cast<cIGZUnknown *>(colorService.mObject));
    QueryService(soundManager, cGZSndMgr::kServiceId, cIGZSndMgr::kIid);
    mSoundManager = cRZAutoRefCount<cIGZSndMgr>(static_cast<cIGZSndMgr *>(soundManager.mObject));

    // The standard colours.
    SetStandardColor(this, 0x68963f7d, kRgbBlack);
    SetStandardColor(this, 0x28963fc5, kRgbDarkRed);
    SetStandardColor(this, 0xa8963f82, kRgbDarkGreen);
    SetStandardColor(this, 0x48963f84, kRgbOlive);
    SetStandardColor(this, 0x68963f8a, kRgbDarkBlue);
    SetStandardColor(this, 0xa8963f8c, kRgbPurple);
    SetStandardColor(this, 0x68963f8f, kRgbTeal);
    SetStandardColor(this, 0x08963f91, kRgbGray);
    SetStandardColor(this, 0x28963f93, kRgbLightGray);
    SetStandardColor(this, 0xe8963f95, kRgbRed);
    SetStandardColor(this, 0x28963f98, kRgbGreen);
    SetStandardColor(this, 0xe8963f9a, kRgbYellow);
    SetStandardColor(this, 0xc8963fa2, kRgbBlue);
    SetStandardColor(this, 0x08963fa5, kRgbCyan);
    SetStandardColor(this, 0x28963fa8, kRgbWhite);
    SetStandardColor(this, 0x88963fab, kRgbDarkGray);
    SetStandardColor(this, 0xa8963fad, kRgbDarkGray);
    SetStandardColor(this, 0x08963faf, kRgbLightGray);
    SetStandardColor(this, 0xa8963fb2, kRgbWhite);
    SetStandardColor(this, 0x88963fb4, kRgbLightGray);
    SetStandardColor(this, 0x08963fb9, kRgbMediumGray);
    SetStandardColor(this, 0x28963fbc, kRgbWhite);
    soundManager.ReleaseObject();
    colorService.ReleaseObject();
    return true;
}

bool cGZWinCtrlMgr::Shutdown()
{
    mColors.clear();
    ReleaseAll(mFonts);
    ReleaseAll(mImages);
    ReleaseAll(mTexts);
    ReleaseAll(mFontStyleNames);
    while (mCreators.size() != 0) static_cast<cIGZWinCtrlMgr *>(this)->RemoveCreator(mCreators.front());
    mColorService.Assign(nullptr);
    mSoundManager.Assign(nullptr);
    mInitialized = false;
    return true;
}

cIGZUnknown *cGZWinCtrlMgr::GetFont(uint32_t id) { return GetEntry(mFonts, id); }
void cGZWinCtrlMgr::SetFont(uint32_t id, cIGZUnknown *font) { SetEntry(mFonts, id, font); }
cIGZUnknown *cGZWinCtrlMgr::GetImage(uint32_t id) { return GetEntry(mImages, id); }
void cGZWinCtrlMgr::SetImage(uint32_t id, cIGZUnknown *image) { SetEntry(mImages, id, image); }
cIGZUnknown *cGZWinCtrlMgr::GetUnidentified8C(uint32_t id) { return GetEntry(mTexts, id); }
void cGZWinCtrlMgr::SetUnidentified8C(uint32_t id, cIGZUnknown *object) { SetEntry(mTexts, id, object); }
cIGZUnknown *cGZWinCtrlMgr::GetUnidentifiedAC(uint32_t id) { return GetEntry(mFontStyleNames, id); }
void cGZWinCtrlMgr::SetUnidentifiedAC(uint32_t id, cIGZUnknown *object) { SetEntry(mFontStyleNames, id, object); }

cIGZUnknown *cGZWinCtrlMgr::GetFontOrDefault(uint32_t id)
{
    cIGZWinCtrlMgr *const self = this;
    cIGZUnknown *const font = self->GetFont(id);
    return font ? font : self->GetFont(kDefaultFont);
}

uint32_t cGZWinCtrlMgr::FindObjectAC(cIGZUnknown *matcher)
{
    const auto *const needle = static_cast<const cIGZString *>(matcher);
    for (const auto &entry : mFontStyleNames)
        if (needle->IsEqual(static_cast<const cIGZString *>(entry.second), true)) return entry.first;
    return 0;
}

uint32_t cGZWinCtrlMgr::GetUnidentifiedD4() { return mDoubleClickTime; }
void cGZWinCtrlMgr::SetUnidentifiedD4(uint32_t value) { mDoubleClickTime = value; }

// --- colours

void cGZWinCtrlMgr::GetColorRGB(uint32_t id, uint8_t *r, uint8_t *g, uint8_t *b)
{
    const auto it = mColors.find(id);
    if (it == mColors.end()) {
        *b = 0;
        *g = 0;
        *r = 0;
        return;
    }
    *r = static_cast<uint8_t>(it->second >> 16);
    *g = static_cast<uint8_t>(it->second >> 8);
    *b = static_cast<uint8_t>(it->second);
}

uint32_t cGZWinCtrlMgr::GetColor(uint32_t id)
{
    const auto it = mColors.find(id);
    if (it == mColors.end() || !mColorService) return 0;
    const uint32_t rgb = it->second;
    return static_cast<nGZGraphic4::cIGZGraphicSystem *>(mColorService.Get())
        ->ConvertRGBToNative(static_cast<uint8_t>(rgb >> 16), static_cast<uint8_t>(rgb >> 8), static_cast<uint8_t>(rgb));
}

void cGZWinCtrlMgr::SetColor(uint32_t id, uint8_t r, uint8_t g, uint8_t b)
{
    const uint32_t rgb = uint32_t(r) << 16 | uint32_t(g) << 8 | b;
    const auto it = mColors.find(id);
    if (it != mColors.end()) mColors.erase(it);
    mColors.insert({id, rgb});
}

void cGZWinCtrlMgr::SetColorFromValue(uint32_t id, uint32_t value)
{
    uint8_t r = 0, g = 0, b = 0;
    if (mColorService)
        static_cast<nGZGraphic4::cIGZGraphicSystem *>(mColorService.Get())->ConvertNativeToRGB(value, &r, &g, &b);
    static_cast<cIGZWinCtrlMgr *>(this)->SetColor(id, r, g, b);
}

// --- the sound manager

void cGZWinCtrlMgr::SetSoundDefaultFlags(uint32_t flags)
{
    if (mSoundManager) mSoundManager->SetDefaultFlags(flags);
}

uint32_t cGZWinCtrlMgr::GetSoundDefaultFlags() { return mSoundManager ? mSoundManager->GetDefaultFlags() : 0; }

uint32_t cGZWinCtrlMgr::GetSoundAlias(uint32_t name) { return mSoundManager ? mSoundManager->GetAlias(name) : 0; }

void cGZWinCtrlMgr::SetSoundAlias(uint32_t name, uint32_t id)
{
    if (mSoundManager) mSoundManager->SetAlias(name, id);
}

// --- creators

bool cGZWinCtrlMgr::AddCreator(cIGZUnknown *creator)
{
    if (!creator) return false;
    void *held = nullptr; // the reference the list keeps
    if (!creator->QueryInterface(cIGZWinCtrlCreator::kIID, &held)) return false;
    static_cast<cIGZWinCtrlMgr *>(this)->RemoveCreator(creator);
    if (!static_cast<cIGZWinCtrlCreator *>(creator)->OnAdd()) return false;
    mCreators.push_front(creator);
    return true;
}

bool cGZWinCtrlMgr::RemoveCreator(cIGZUnknown *creator)
{
    for (auto it = mCreators.begin(); it != mCreators.end(); ++it) {
        if (*it != creator) continue;
        static_cast<cIGZWinCtrlCreator *>(*it)->OnRemove();
        (*it)->Release();
        mCreators.erase(it);
        return true;
    }
    return false;
}

bool cGZWinCtrlMgr::CreateControl(uint32_t type, uint32_t iid, void **out)
{
    for (cIGZUnknown *creator : mCreators)
        if (static_cast<cIGZWinCtrlCreator *>(creator)->CreateControl(type, iid, out)) return true;
    return static_cast<cIGZWinCtrlMgr *>(this)->CreateDefaultControl(type, iid, out);
}

// --- the control creators

cIGZUnknown *cGZWinCtrlMgr::CreateButton(uint32_t imageKind, uint32_t windowId, void *caption, cIGZUnknown *image,
                                         int32_t *imageRect, uint32_t style)
{
    cIGZWinCtrlMgr *const self = this;
    cIGZUnknown *button = nullptr;
    if (!GetClassObject(0x22ecfc47, cIGZWinBtn::kIID, &button)) button = NewButton();
    auto *const btn = static_cast<cIGZWinBtn *>(button);
    cIGZWin *const window = btn->GetWindow();
    cIGZUnknown *const font = self->GetFont(0x68963c54);
    if (!image) image = self->GetImage(0xe8963ef1);
    window->SetID(windowId);
    window->SetCaption(static_cast<const cIGZString *>(caption));
    window->SetNativeBackgroundColor(self->GetColor(0x28963f93));
    btn->SetFont(static_cast<cIGZFont *>(font));
    btn->SetImage(imageKind, static_cast<cIGZLegacyImage *>(image), imageRect);
    window->SetKey(style);
    return button;
}

cIGZUnknown *cGZWinCtrlMgr::CreateButtonKind2(uint32_t windowId, void *caption, cIGZUnknown *image, int32_t *imageRect,
                                              uint32_t style)
{
    return static_cast<cIGZWinCtrlMgr *>(this)->CreateButton(2, windowId, caption, image, imageRect, style);
}
cIGZUnknown *cGZWinCtrlMgr::CreateButtonKind3(uint32_t windowId, void *caption, cIGZUnknown *image, int32_t *imageRect,
                                              uint32_t style)
{
    return static_cast<cIGZWinCtrlMgr *>(this)->CreateButton(3, windowId, caption, image, imageRect, style);
}
cIGZUnknown *cGZWinCtrlMgr::CreateButtonKind4(uint32_t windowId, void *caption, cIGZUnknown *image, int32_t *imageRect,
                                              uint32_t style)
{
    return static_cast<cIGZWinCtrlMgr *>(this)->CreateButton(4, windowId, caption, image, imageRect, style);
}
cIGZUnknown *cGZWinCtrlMgr::CreateButtonKind2B(uint32_t windowId, void *caption, cIGZUnknown *image, int32_t *imageRect,
                                               uint32_t style)
{
    return static_cast<cIGZWinCtrlMgr *>(this)->CreateButton(2, windowId, caption, image, imageRect, style);
}
cIGZUnknown *cGZWinCtrlMgr::CreateButtonKind3B(uint32_t windowId, void *caption, cIGZUnknown *image, int32_t *imageRect,
                                               uint32_t style)
{
    return static_cast<cIGZWinCtrlMgr *>(this)->CreateButton(3, windowId, caption, image, imageRect, style);
}
cIGZUnknown *cGZWinCtrlMgr::CreateButtonKind4B(uint32_t windowId, void *caption, cIGZUnknown *image, int32_t *imageRect,
                                               uint32_t style)
{
    return static_cast<cIGZWinCtrlMgr *>(this)->CreateButton(4, windowId, caption, image, imageRect, style);
}
cIGZUnknown *cGZWinCtrlMgr::CreateButtonKind4C(uint32_t windowId, void *caption, cIGZUnknown *image, int32_t *imageRect,
                                               uint32_t style)
{
    return static_cast<cIGZWinCtrlMgr *>(this)->CreateButton(4, windowId, caption, image, imageRect, style);
}

cIGZUnknown *cGZWinCtrlMgr::CreateText(uint32_t windowId, void *caption)
{
    cIGZWinCtrlMgr *const self = this;
    cIGZUnknown *control = nullptr;
    if (!GetClassObject(0x592, cIGZWinText::kIID, &control)) {
        cIGZWinText *label = new cGZWinText;
        label->AddRef(); // the caller's reference
        control = label;
    }
    cIGZWinText *const text = static_cast<cIGZWinText *>(control); // queried for cIGZWinText
    cIGZWin *const window = text->GetWindow();
    cIGZFont *const font = static_cast<cIGZFont *>(self->GetFont(kDefaultFont)); // the font table holds fonts
    const uint32_t fontColor = font ? font->GetColour() : 0;
    window->SetID(windowId);
    window->SetCaption(static_cast<const cIGZString *>(caption));
    text->SetFont(font);
    text->SetTextColor(fontColor);
    text->SetAlignment(1);
    text->SetFill(false);
    text->SetStyle(cIGZWinText::kStyleWrap, false);
    text->SizeToText(false, false);
    return text;
}

cIGZUnknown *cGZWinCtrlMgr::CreateOptionGroup(uint32_t windowId, void *caption, int32_t *rect)
{
    cIGZWinCtrlMgr *const self = this;
    cIGZUnknown *group = nullptr;
    if (!GetClassObject(0xa1336cc1, cIGZWinOptGrp::kIID, &group)) {
        cIGZWinOptGrp *face = new cGZWinOptGrp;
        face->AddRef(); // the caller's reference
        group = face;
    }
    auto *const optGrp = static_cast<cIGZWinOptGrp *>(group);
    auto *const window = As<cIGZWin>(optGrp->GetWindow());
    window->SetID(windowId);
    window->SetCaption(static_cast<const cIGZString *>(caption));
    // Original passes (left, right, top, bottom) to SetArea (slot 64).
    if (rect) window->SetArea(rect[0], rect[2], rect[1], rect[3]);
    optGrp->SetFlag(cIGZWinOptGrp::kFlagMainCaption, true);
    optGrp->SetFlag(cIGZWinOptGrp::kFlagDrawFill, false);
    optGrp->SetFlag(cIGZWinOptGrp::kFlagOutline, true);
    const uint32_t c1 = self->GetColor(0xa8963fad);
    const uint32_t c2 = self->GetColor(0x08963faf);
    const uint32_t c3 = self->GetColor(0xa8963fad);
    const uint32_t c4 = self->GetColor(0xa8963fad);
    optGrp->SetOutlineColors(c4, c3, c2, c1);
    optGrp->SetAutofill(0, rect ? static_cast<uint32_t>(rect[3] - rect[1]) : 0x80u);
    return group;
}

cIGZUnknown *cGZWinCtrlMgr::CreateBitmap(uint32_t windowId, cIGZUnknown *image, bool fitImage)
{
    cIGZUnknown *bitmap = nullptr;
    if (!GetClassObject(cIGZWinBitmap::kClassID, cIGZWinBitmap::kIID, &bitmap)) {
        cIGZWinBitmap *face = new cGZWinBMP;
        face->AddRef(); // the caller's reference
        bitmap = face;
    }
    auto *const bmp = static_cast<cIGZWinBitmap *>(bitmap);
    auto *const window = static_cast<cIGZWin *>(bmp->GetWindow());
    auto *const img = static_cast<cIGZLegacyImage *>(image);
    window->SetID(windowId);
    bmp->SetImage(img);
    if (fitImage && img) {
        const int32_t height = img->GetHeight();
        const int32_t width = img->GetWidth();
        window->SetSize(width, height);
    }
    return bitmap;
}

cIGZUnknown *cGZWinCtrlMgr::CreateSlider(uint32_t windowId, uint32_t orientation, uint32_t a, uint32_t b, uint32_t c)
{
    cIGZUnknown *slider = nullptr;
    if (!GetClassObject(0x21325208, cIGZWinSlider::kIID, &slider)) {
        cIGZWinSlider *face = new cGZWinSlider;
        face->AddRef(); // the caller's reference
        slider = face;
    }
    auto *const sl = static_cast<cIGZWinSlider *>(slider);
    static_cast<cIGZWin *>(sl->GetWindow())->SetID(windowId);
    sl->SetDirection(orientation);
    cIGZUnknown *const thumb =
        static_cast<cIGZWinCtrlMgr *>(this)->GetImage(orientation == 1 ? 0x88963ec1 : 0xa8963ec4);
    sl->SetImage(static_cast<cIGZLegacyImage *>(thumb), nullptr);
    sl->SetMin(static_cast<int32_t>(a));
    sl->SetMax(static_cast<int32_t>(b));
    sl->SetValue(static_cast<int32_t>(c));
    return slider;
}

cIGZUnknown *cGZWinCtrlMgr::CreateScrollbar(uint32_t windowId, uint32_t orientation, uint32_t a, uint32_t b, uint32_t c)
{
    cIGZUnknown *scrollbar = nullptr;
    if (!GetClassObject(0x61325a2e, cIGZWinScrollbar::kIID, &scrollbar)) {
        cIGZWinScrollbar *face = new cGZWinScrollbar;
        face->AddRef(); // the caller's reference
        scrollbar = face;
    }
    auto *const sb = static_cast<cIGZWinScrollbar *>(scrollbar);
    auto *const window = static_cast<cIGZWin *>(sb->GetWindow());
    cIGZWinSlider *const bar = sb->GetSlider();
    cIGZUnknown *const thumb = static_cast<cIGZWinCtrlMgr *>(this)->GetImage(0xe8963ec7);
    window->SetID(windowId);
    bar->SetDirection(orientation);
    bar->SetImage(static_cast<cIGZLegacyImage *>(thumb), nullptr);
    bar->SetMin(static_cast<int32_t>(a));
    bar->SetMax(static_cast<int32_t>(b));
    sb->SetValue(static_cast<int32_t>(c));
    return scrollbar;
}

cIGZUnknown *cGZWinCtrlMgr::CreateSpinner(uint32_t windowId, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e)
{
    cIGZWinCtrlMgr *const self = this;
    cIGZUnknown *spinner = nullptr;
    if (!GetClassObject(0x612ce0c4, cIGZWinSpinner::kIID, &spinner)) {
        cIGZWinSpinner *face = new cGZWinSpinner;
        face->AddRef(); // the caller's reference
        spinner = face;
    }
    auto *const sp = static_cast<cIGZWinSpinner *>(spinner);
    auto *const window = static_cast<cIGZWin *>(sp->GetWindow());
    cIGZUnknown *const arrows = self->GetImage(0x68963ed6);
    const uint32_t light = self->GetColor(0xa8963fad);
    const uint32_t dark = self->GetColor(0x08963faf);
    sp->SetImage(static_cast<cIGZLegacyImage *>(arrows), nullptr);
    sp->SetRange(static_cast<int32_t>(b), static_cast<int32_t>(c));
    sp->SetValue(static_cast<int32_t>(e));
    sp->SetStepSize(static_cast<int32_t>(d));
    sp->SetDigits(a);
    sp->SetOutlineColors(light, light, dark, dark);
    sp->SetColor(2, self->GetColor(0x28963f93));
    window->SetID(windowId);
    return spinner;
}

cIGZUnknown *cGZWinCtrlMgr::CreateLineInput(uint32_t windowId, uint32_t a)
{
    cIGZWinCtrlMgr *const self = this;
    cIGZUnknown *input = nullptr;
    if (!GetClassObject(0x21335c5a, cIGZWinLineInput::kIID, &input)) {
        cIGZWinLineInput *face = new cGZWinLineInput(true);
        face->AddRef(); // the caller's reference
        input = face;
    }
    auto *const li = static_cast<cIGZWinLineInput *>(input);
    ifaces::cIGZWin *const window = li->GetWindow();
    li->SetEditable(a);
    li->SetOutlineStyle(2);
    li->SetBorderColor(0, self->GetColor(0xa8963fad));
    li->SetBorderColor(1, self->GetColor(0x08963faf));
    window->SetID(windowId);
    return input;
}

// --- the default controls

bool cGZWinCtrlMgr::CreateDefaultControl(uint32_t type, uint32_t iid, void **out)
{
    cIGZWinCtrlMgr *const self = this;
    cIGZUnknown *control = nullptr;
    bool done = false;

    // Made through the creators above, then queried and released.
    switch (type) {
    case kTypeButtonKind2:
    case kTypeButtonKind3:
    case kTypeButtonImage2:
    case kTypeButtonImage3:
    case kTypeText: {
        alignas(4) uint8_t storage[sizeof(cRZString)];
        auto *caption = reinterpret_cast<cRZString *>(storage);
        caption->Construct();
        if (type == kTypeButtonKind2) control = self->CreateButtonKind2(0, caption, nullptr, nullptr, 0);
        else if (type == kTypeButtonKind3) control = self->CreateButtonKind3(0, caption, nullptr, nullptr, 0);
        else if (type == kTypeButtonImage2) control = self->CreateButton(2, 0, caption, nullptr, nullptr, 0);
        else if (type == kTypeButtonImage3) control = self->CreateButton(3, 0, caption, nullptr, nullptr, 0);
        else control = self->CreateText(0, caption);
        caption->Destruct();
        done = true;
        break;
    }
    case kTypeScrollbarH:
        control = self->CreateScrollbar(0, 1, 0, 200, 100);
        done = true;
        break;
    case kTypeScrollbarV:
        control = self->CreateScrollbar(0, 2, 0, 200, 100);
        done = true;
        break;
    case kTypeLineInput:
        control = self->CreateLineInput(0, 1);
        done = true;
        break;
    default:
        break;
    }
    if (done) {
        const bool found = control->QueryInterface(iid, out);
        control->Release();
        return found;
    }

    if (type == kTypeSizedClass231a) {
        // A control of type 0xe8963e41 (through the creators) with its height set to 1.5 lines of the default font.
        bool found = false;
        void *rawList = nullptr;
        if (self->CreateControl(kTypeClass231a, cIGZWinTextEdit::kIID, &rawList)) {
            auto *const list = static_cast<cIGZUnknown *>(rawList);
            found = list->QueryInterface(iid, out);
            if (found) {
                auto *const textEdit = static_cast<cIGZWinTextEdit *>(list);
                cIGZUnknown *const font = self->GetFont(kDefaultFont);
                int32_t height = 0x10;
                if (font) {
                    const auto line = static_cast<int32_t>(static_cast<cIGZFont *>(font)->GetLineHeight(0, 0));
                    height = static_cast<int32_t>(static_cast<float>(line) * 1.5f);
                }
                textEdit->SetFontObject(font);
                textEdit->SetFlagBits(0x200);
                textEdit->SetArea(0, 0, 0x10, height);
                textEdit->Autofit();
            }
            list->Release();
        }
        return found;
    }

    // Made here: from the COM object, else new and the control's constructor.
    switch (type) {
    case kTypeWindow:
        if (!GetClassObject(cIGZWinGen::kClassID, cIGZWinGen::kIID, &control)) control = NewWindow();
        break;
    case kTypeBitmap:
        if (!GetClassObject(cIGZWinBitmap::kClassID, cIGZWinBitmap::kIID, &control)) {
            cIGZWinBitmap *face = new cGZWinBMP;
            face->AddRef(); // the caller's reference
            control = face;
        }
        break;
    case kTypeButtonA:
    case kTypeButtonB:
        if (!GetClassObject(0x22ecfc47, cIGZWinBtn::kIID, &control)) control = NewButton();
        break;
    case kTypeClass598:
        if (!GetClassObject(cIGZWinListBox::kClassID, cIGZWinListBox::kIID, &control)) {
            cIGZWinListBox *face = new cGZWinListBox(false);
            face->AddRef(); // the caller's reference
            control = face;
        }
        break;
    case kTypeClass231a:
        if (!GetClassObject(cIGZWinTextEdit::kClassID, cIGZWinTextEdit::kIID, &control)) {
            cIGZWinTextEdit *face = new cGZWinTextEdit(cGZWinTextEdit::kDefaultFlags);
            face->AddRef(); // the caller's reference
            control = face;
        }
        break;
    case kTypeOptionGroup:
        if (!GetClassObject(0xa1336cc1, cIGZWinOptGrp::kIID, &control)) {
            cIGZWinOptGrp *face = new cGZWinOptGrp;
            face->AddRef(); // the caller's reference
            control = face;
        }
        break;
    default:
        return false;
    }
    const bool found = control->QueryInterface(iid, out);
    if (found) {
        switch (type) {
        case kTypeButtonA:
        case kTypeButtonB: {
            cIGZUnknown *const image = self->GetImage(type == kTypeButtonA ? 0xa8963ef3 : 0xc8963ef6);
            cIGZUnknown *const font = GetFontOrDefault(0xc8963c5c);
            int32_t rect[4];
            if (image) {
                static_cast<cIGZLegacyImage *>(image)->GetImageRect(rect);
            } else {
                const int32_t height =
                    font ? static_cast<int32_t>(static_cast<cIGZFont *>(font)->GetLineHeight(0, 0)) : 0x20;
                rect[0] = 0;
                rect[1] = 0;
                rect[2] = 0x80;
                rect[3] = height;
            }
            auto *const button = static_cast<cIGZWinBtn *>(control);
            button->SetFont(static_cast<cIGZFont *>(font));
            button->SetColor(4, static_cast<int32_t>(self->GetColor(0x08963fb9)));
            button->SetColor(2, static_cast<int32_t>(self->GetColor(0x28963fbc)));
            button->SetColor(0, static_cast<int32_t>(self->GetColor(0x08963fb7)));
            button->SetAlignment(2);
            button->SetMargins2(2, 2);
            button->SetImage(4, static_cast<cIGZLegacyImage *>(image), rect);
            break;
        }
        case kTypeClass598: {
            auto *const listBox = static_cast<cIGZWinListBox *>(control);
            uint8_t r, g, b;
            self->GetColorRGB(0xa8963fb2, &r, &g, &b);
            static_cast<cIGZWin *>(listBox->GetWindow())->SetBackgroundColor(r, g, b);
            listBox->SetFontObject(self->GetFont(kDefaultFont));
            listBox->SetColor(0, self->GetColor(0x08963fb7));
            listBox->SetColor(2, self->GetColor(0x28963fbc));
            listBox->SetColor(1, self->GetColor(0x08963fb9));
            listBox->SetHighlightColor(self->GetColor(0x88963fb4));
            listBox->SetAlpha(1.0f);
            listBox->SetOutline(true);
            listBox->SetSunken(true);
            const uint32_t lines = self->GetColor(0x08963faf);
            const uint32_t back = self->GetColor(0xa8963fad);
            listBox->SetOutlineColors(back, lines);
            break;
        }
        case kTypeClass231a: {
            auto *const textEdit = static_cast<cIGZWinTextEdit *>(control);
            textEdit->SetFontObject(self->GetFont(kDefaultFont));
            textEdit->ClearFlagBits(0x200);
            textEdit->SetBackgroundColor(self->GetColor(0xa8963fb2));
            textEdit->SetHighlightColor(self->GetColor(0x88963fb4));
            textEdit->SetColor(4, self->GetColor(0x28963fbc));
            const uint32_t text = self->GetColor(0x08963fb7);
            textEdit->SetColor(0, text);
            textEdit->SetDefaultTextColor(text);
            textEdit->SetCaretColor(text);
            textEdit->SetOutlineColor(true, text);
            break;
        }
        case kTypeOptionGroup: {
            auto *const group = static_cast<cIGZWinOptGrp *>(control);
            group->SetFlag(cIGZWinOptGrp::kFlagMainCaption, true);
            group->SetFlag(cIGZWinOptGrp::kFlagDrawFill, false);
            group->SetFlag(cIGZWinOptGrp::kFlagOutline, true);
            const uint32_t c1 = self->GetColor(0xa8963fad);
            const uint32_t c2 = self->GetColor(0x08963faf);
            const uint32_t c3 = self->GetColor(0xa8963fad);
            const uint32_t c4 = self->GetColor(0xa8963fad);
            group->SetOutlineColors(c4, c3, c2, c1);
            break;
        }
        default:
            break;
        }
    }
    control->Release();
    return found;
}
