#include "ui/cTSUIWinListBox.h"

#include <cstdlib>
#include <utility>

#include "game/vtable.h"
#include "gz/cIGZWin.h"
#include "gz/cGZWinCtrlMgr.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "misc/UtilitiesC.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZString.h"
#include "simantics/ServiceRefVector.h"
#include "ts/NeighborQueries.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSPerson.h"
#include "ts/cTSRelationshipTable.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSUIPaintingService.h"

// ── property-key literals ───────────────────────────────────────────────────
static constexpr const char *kKeyFont = "kListBoxFont";
static constexpr const char *kKeyRowHeight = "kListBoxRowHeight";
static constexpr const char *kKeyScrollbarArrows = "kListBoxScrollbarArrows";
static constexpr const char *kKeyScrollbarContainer = "kListBoxScrollbarContainer";
static constexpr const char *kKeyScrollbarThumb = "kListBoxScrollbarThumb";
static constexpr const char *kKeyTextColorNormal = "kListBoxTextColorNormal";
static constexpr const char *kKeyTextColorSelected = "kListBoxTextColorSelected";
static constexpr const char *kKeyTextColorHighlighted = "kListBoxTextColorHighlited";
static constexpr const char *kKeyTextColorDisabled = "kListBoxTextColorDisabled";
static constexpr const char *kKeyBgColorNormal = "kListBoxBgColorNormal";
static constexpr const char *kKeyBgColorSelected = "kListBoxSelectedRowColor";
static constexpr const char *kKeyBgColorHighlighted = "kListBoxBgColorHighlited";
static constexpr const char *kKeyBgColorDisabled = "kListBoxBgColorDisabled";
static constexpr const char *kKeyLearnedBehaviorsMask = "kLearnedBehaviorsTypeMask";

// 0xff6da5b6 ── default background color for all four states (selected/hover/normal/disabled).
static constexpr uint32_t kDefaultBgColor = 0xff6da5b6;

// IID for cIGZLegacyImage passed to LoadUIImageResource.
static constexpr uint32_t kLegacyImageIid = 0x20732180;

// ── standalone helpers ──────────────────────────────────────────────────────

bool GetNumericProperty(cTSUIPropertyTable *props, const char *key, uint32_t *out)
{
    const char *text = props->GetText(key);
    if (!text) return false;
    *out = StringKeyParser::ParseNumber(text);
    return true;
}

// 0x744b8f (via thunk 0x744b34): parses a decimal "R,G,B" triple from the property text; each
// component is atoi'd independently and written to byte[2], byte[1], byte[0] of *out respectively,
// preserving the high byte (alpha) from the caller's pre-initialised value.
static bool ParseColorProperty(cTSUIPropertyTable *props, const char *key, uint32_t *out)
{
    const char *text = props->GetText(key);
    if (!text) return false;
    cRZString str(text), r, g;
    str.SplitAt(',', r);
    str.SplitAt(',', g);
    uint8_t *p = reinterpret_cast<uint8_t *>(out);
    p[2] = static_cast<uint8_t>(std::atoi(r.ToChar()));
    p[1] = static_cast<uint8_t>(std::atoi(g.ToChar()));
    p[0] = static_cast<uint8_t>(std::atoi(str.ToChar()));
    return true;
}

// ── cTSUIWinListBox ─────────────────────────────────────────────────────────

cTSUIWinListBox::cTSUIWinListBox(cITSWinListBox *listBox) : mListBox(listBox)
{
    if (listBox) listBox->AddRef();
}

bool cTSUIWinListBox::Init(cTSUIPropertyTable *props)
{
    if (props->mProperties.empty() || !mListBox) return false;

    // Font: query the ctrl-manager for the font id; SetFont if found.
    // GetFont returns a borrowed pointer; the original assigns it into a smart pointer (AddRef + Release).
    ServiceQueryHolder ctrlMgr{nullptr};
    ctrlMgr.QueryWithIdsC();
    if (ctrlMgr.mObject) {
        uint32_t fontId = kDefaultFont;
        GetNumericProperty(props, kKeyFont, &fontId);
        cIGZUnknown *font = static_cast<cIGZWinCtrlMgr *>(ctrlMgr.mObject)->GetFont(fontId);
        if (font) {
            font->AddRef();
            mListBox->SetFont(reinterpret_cast<cIGZFont *>(font));
            font->Release();
        }
    }

    // Row height (default 20).
    uint32_t rowHeight = 0x14;
    GetNumericProperty(props, kKeyRowHeight, &rowHeight);
    mListBox->SetRowHeight(rowHeight);

    // Visible row count = win height / row height (via AsIGZWin→GetHeight and GetRowHeight).
    cIGZWin *win = mListBox->AsIGZWin();
    uint32_t rowH = mListBox->GetRowHeight();
    uint32_t winH = static_cast<uint32_t>(win->GetHeight());
    mListBox->SetVisibleRowCount(winH / rowH);

    // Transparent background (always set to 1 by cTSWinLearnedBehaviorsListBox callers).
    mListBox->SetTransparentBackground(true);

    // Scrollbar images (optional).
    cIGZLegacyImage *arrowsImg = nullptr;
    cIGZLegacyImage *containerImg = nullptr;
    cIGZLegacyImage *thumbImg = nullptr;

    uint32_t arrowsId = 0;
    if (GetNumericProperty(props, kKeyScrollbarArrows, &arrowsId)) {
        if (arrowsImg) { arrowsImg->Release(); arrowsImg = nullptr; }
        void *raw = nullptr;
        ui_image::LoadUIImageResource(arrowsId, kLegacyImageIid, &raw, kImageGroupId);
        arrowsImg = static_cast<cIGZLegacyImage *>(raw);
    }
    uint32_t containerId = 0;
    if (GetNumericProperty(props, kKeyScrollbarContainer, &containerId)) {
        if (containerImg) { containerImg->Release(); containerImg = nullptr; }
        void *raw = nullptr;
        ui_image::LoadUIImageResource(containerId, kLegacyImageIid, &raw, kImageGroupId);
        containerImg = static_cast<cIGZLegacyImage *>(raw);
    }
    uint32_t thumbId = 0;
    if (GetNumericProperty(props, kKeyScrollbarThumb, &thumbId)) {
        if (thumbImg) { thumbImg->Release(); thumbImg = nullptr; }
        void *raw = nullptr;
        ui_image::LoadUIImageResource(thumbId, kLegacyImageIid, &raw, kImageGroupId);
        thumbImg = static_cast<cIGZLegacyImage *>(raw);
    }
    mListBox->SetScrollbar(true, false, arrowsImg, containerImg, thumbImg, 3);

    // Text colours (optional).
    uint32_t colour = 0xff000000;
    if (ParseColorProperty(props, kKeyTextColorNormal, &colour))
        mListBox->SetDefaultTextColor(0, colour);
    colour = 0xff000000;
    if (ParseColorProperty(props, kKeyTextColorSelected, &colour))
        mListBox->SetDefaultTextColor(1, colour);
    colour = 0xff000000;
    if (ParseColorProperty(props, kKeyTextColorHighlighted, &colour))
        mListBox->SetDefaultTextColor(2, colour);
    colour = 0xff000000;
    if (ParseColorProperty(props, kKeyTextColorDisabled, &colour))
        mListBox->SetDefaultTextColor(3, colour);

    // Background colours (default kDefaultBgColor; always set even if no property).
    colour = kDefaultBgColor;
    ParseColorProperty(props, kKeyBgColorNormal, &colour);
    mListBox->SetNormalBgColor(colour, true);

    colour = kDefaultBgColor;
    ParseColorProperty(props, kKeyBgColorSelected, &colour);
    mListBox->SetSelectedBgColor(colour, true);

    colour = kDefaultBgColor;
    ParseColorProperty(props, kKeyBgColorHighlighted, &colour);
    mListBox->SetHoverBgColor(colour, true);

    colour = kDefaultBgColor;
    ParseColorProperty(props, kKeyBgColorDisabled, &colour);
    mListBox->SetDisabledBgColor(colour, true);

    // Release temporary image refs and ctrlMgr (matching original stack unwind order).
    if (thumbImg) thumbImg->Release();
    if (containerImg) containerImg->Release();
    if (arrowsImg) arrowsImg->Release();
    ctrlMgr.ReleaseObject();

    return true;
}

uint32_t cTSUIWinListBox::GetCellStyle()
{
    return 0xcccc;
}

bool cTSUIWinListBox::IsListBoxEmpty() const
{
    return mListBox && mListBox->GetRowCount() == 0;
}

bool cTSUIWinListBox::Attach(cITSWinListBox *listBox)
{
    if (!listBox) return false;
    cTSUIPropertyTable props;
    return props.LoadFromChild(listBox->AsIGZWin(), GetCellStyle()) && Attach(listBox, &props);
}

bool cTSUIWinListBox::Attach(cITSWinListBox *listBox, cTSUIPropertyTable *props)
{
    if (listBox) listBox->AddRef();
    if (cITSWinListBox *const old = std::exchange(mListBox, listBox)) old->Release();
    return Init(props);
}

void cTSUIWinListBox::Detach()
{
    if (cITSWinListBox *const old = std::exchange(mListBox, nullptr)) old->Release();
}

void cTSUIWinListBox::SetShown(bool shown)
{
    if (!mListBox) return;
    cIGZWin *const window = mListBox->AsIGZWin();
    if (shown) {
        window->SetVisible(true);
    } else {
        window->Hide();
    }
}

// ── cTSUIWinListBox adapter bodies ──────────────────────────────────────────

cTSUIWinListBox *__fastcall cTSUIWinListBoxAdapters::Ctor(cTSUIWinListBox *self, void *,
                                                          cITSWinListBox *listBox)
{
    return new (self) cTSUIWinListBox(listBox);
}

bool __fastcall cTSUIWinListBoxAdapters::Init(cTSUIWinListBox *self, void *,
                                              cTSUIPropertyTable *props)
{
    return self->cTSUIWinListBox::Init(props);
}

uint32_t __fastcall cTSUIWinListBoxAdapters::GetCellStyle(cTSUIWinListBox *self, void *)
{
    return self->cTSUIWinListBox::GetCellStyle();
}

bool __fastcall cTSUIWinListBoxAdapters::IsListBoxEmpty(const cTSUIWinListBox *self, void *)
{
    return self->cTSUIWinListBox::IsListBoxEmpty();
}

bool __fastcall cTSUIWinListBoxAdapters::Attach(cTSUIWinListBox *self, void *, cITSWinListBox *listBox)
{
    return self->Attach(listBox);
}

bool __fastcall cTSUIWinListBoxAdapters::AttachWithProperties(cTSUIWinListBox *self, void *, cITSWinListBox *listBox,
                                                              cTSUIPropertyTable *props)
{
    return self->Attach(listBox, props);
}

void __fastcall cTSUIWinListBoxAdapters::Detach(cTSUIWinListBox *self) { self->Detach(); }

void __fastcall cTSUIWinListBoxAdapters::SetShown(cTSUIWinListBox *self, void *, bool shown) { self->SetShown(shown); }

bool __fastcall cTSUIWinListBoxAdapters::GetNumericProperty(cTSUIPropertyTable *self, void *,
                                                            const char *key, uint32_t *out)
{
    return ::GetNumericProperty(self, key, out);
}

bool __fastcall cTSUIWinListBoxAdapters::ParseColorProperty(cTSUIPropertyTable *self, void *,
                                                            const char *key, uint32_t *out)
{
    return ::ParseColorProperty(self, key, out);
}

// ── cTSWinSimListBox ────────────────────────────────────────────────────────

static const char *GetSimListIconKey(uint32_t idx)
{
    switch (idx) {
    case 0: return "kListBoxIconBestFriend";
    case 1: return "kListBoxIconFriend";
    case 2: return "kListBoxIconPetFriend";
    case 3: return "kListBoxIconEnemy";
    case 4: return "kListBoxIconCrush";
    case 5: return "kListBoxIconLove";
    case 6: return "kListBoxIconMine";
    case 7: return "kListBoxIconPack";
    case 8: return "kListBoxIconMaster";
    default: return nullptr;
    }
}

cTSWinSimListBox::cTSWinSimListBox(cITSWinListBox *listBox)
    : cTSUIWinListBox(listBox)
    , mImages{}
{
}

cTSWinSimListBox::~cTSWinSimListBox()
{
    mOwnIds.reset();
    mSharedIds = nullptr;
    mRelationships = nullptr;
    mPerson = nullptr;
    mNeighbor = nullptr;
    for (int i = 8; i >= 0; --i)
        mImages[i].ReleaseUnguarded();
    if (mListBox) mListBox->Release();
}

int8_t __cdecl cTSWinSimListBox::CompareNeighborsByName(uint32_t, uint32_t, uint32_t rowKeyA, uint32_t rowKeyB, bool)
{
    auto *const globals = As<ifaces::cITSGlobals>(TSGlobals());
    ifaces::cITSNeighborManager *const neighborMgr = globals->GetNeighborManager();
    if (!neighborMgr) return 0;

    ifaces::cITSNeighbor *const neighborA = neighborMgr->GetNeighbor(static_cast<int32_t>(rowKeyA), 1);
    ifaces::cITSNeighbor *const neighborB = neighborMgr->GetNeighbor(static_cast<int32_t>(rowKeyB), 1);
    if (!neighborA || !neighborB) return 0;

    cRZString nameA;
    neighborA->GetDisplayName(nameA.AsInterface());
    cRZString nameB;
    neighborB->GetDisplayName(nameB.AsInterface());
    return static_cast<int8_t>(nameA.CompareTo(*nameB.AsInterface(), true));
}

bool cTSWinSimListBox::Init(cTSUIPropertyTable *props)
{
    if (!cTSUIWinListBox::Init(props)) return false;

    uint32_t maxIconWidth = 1;
    for (uint32_t i = 0; i < 9; ++i) {
        uint32_t instanceId = 0;
        const char *key = GetSimListIconKey(i);
        if (key && GetNumericProperty(props, key, &instanceId)) {
            ui_image::LoadUIImageResource(instanceId, kLegacyImageIid, &mImages[i].mObject,
                                          kImageGroupId);
            if (mImages[i].mObject) {
                uint32_t w = static_cast<uint32_t>(
                    static_cast<cIGZLegacyImage *>(mImages[i].mObject)->GetWidth());
                if (maxIconWidth < w) maxIconWidth = w;
            }
        }
    }

    cIGZWin *win = mListBox->AsIGZWin();
    uint32_t winW = static_cast<uint32_t>(win->GetWidth());
    mListBox->AddColumn(winW - maxIconWidth);
    mListBox->AddColumn(maxIconWidth);
    mListBox->AddSortCriterion(0, true, &cTSWinSimListBox::CompareNeighborsByName);
    return true;
}

cTSWinSimListBox *__fastcall cTSWinSimListBoxAdapters::Ctor(cTSWinSimListBox *self, void *,
                                                            cITSWinListBox *listBox)
{
    return new (self) cTSWinSimListBox(listBox);
}

void __fastcall cTSWinSimListBoxAdapters::Dtor(cTSWinSimListBox *self, void *)
{
    self->cTSWinSimListBox::~cTSWinSimListBox();
}

bool __fastcall cTSWinSimListBoxAdapters::Init(cTSWinSimListBox *self, void *,
                                               cTSUIPropertyTable *props)
{
    return self->cTSWinSimListBox::Init(props);
}

void cTSWinSimListBox::SetPerson(cITSPerson *person)
{
    mPerson = person;
    mNeighbor = NeighborOfPerson(reinterpret_cast<ifaces::cITSPerson *>(person));
    mRelationships = mNeighbor ? static_cast<cITSRelationshipTable *>(mNeighbor->GetRelationshipTable()) : nullptr;
}

void cTSWinSimListBox::SetIds(const std::set<int32_t> *ids, bool refresh)
{
    mSharedIds = nullptr;
    if (ids) {
        if (!mOwnIds) mOwnIds = std::make_unique<std::vector<int32_t>>();
        mOwnIds->assign(ids->begin(), ids->end());
    } else {
        mOwnIds.reset();
    }
    if (refresh) Refresh();
}

uint32_t cTSWinSimListBox::GetSelectedNeighborId() { return mListBox ? mListBox->GetFirstSelectedRowKey() : 0; }

// The icon of the strongest of the relationship's bits (the second value the relationship table keeps for a neighbour);
// null for none of them.
const RZAutoRef *cTSWinSimListBox::IconOf(uint32_t relationship, bool neighborIsPet, bool personIsHuman) const
{
    if (relationship & 0x2) return &mImages[kLove];
    if (relationship & 0x1) return &mImages[kCrush];
    if (relationship & 0x400) return &mImages[kMaster];
    if (relationship & 0x800) return &mImages[kMine];
    if (relationship & 0x20) return &mImages[kBestFriend];
    if (relationship & 0x10) return &mImages[neighborIsPet && personIsHuman ? kPetFriend : kFriend];
    if (relationship & 0x200) return &mImages[kPack];
    if (relationship & 0x80) return &mImages[kEnemy];
    return nullptr;
}

void cTSWinSimListBox::Refresh()
{
    constexpr uint32_t kSpecies = 0xba; // the person data word; 0 for a human
    constexpr uint32_t kRelationshipBits = 1;

    if (!mListBox) return;
    mListBox->ClearRows(true);
    const std::vector<int32_t> *const ids = mSharedIds ? mSharedIds : mOwnIds.get();
    if (!ids) return;
    ifaces::cITSNeighborManager *const neighbors = As<ifaces::cITSGlobals>(TSGlobals())->GetNeighborManager();
    if (!neighbors) return;

    int32_t species = -1;
    if (mPerson) {
        species = static_cast<int16_t>(mPerson->GetPersonData(kSpecies, 1));
    } else if (mNeighbor) {
        species = static_cast<int16_t>(mNeighbor->GetAttribute(kSpecies));
    }

    for (const int32_t id : *ids) {
        auto *const neighbor = reinterpret_cast<cITSNeighbor *>(neighbors->GetNeighbor(id, 1));
        if (!neighbor) continue;
        cRZString name;
        neighbor->BuildDisplayName(&name);
        mListBox->AddTextRow(&name, nullptr, 0, static_cast<uint32_t>(id));
        if (!mRelationships || mRelationships->GetValueCount(id) <= kRelationshipBits) continue;
        const bool isPet = neighbor->GetAttribute(kSpecies) != 0;
        const uint32_t row = mListBox->GetRowCount() - 1;
        const RZAutoRef *const icon = IconOf(mRelationships->GetValue(id, kRelationshipBits), isPet, species == 0);
        if (icon && icon->mObject) mListBox->AddImageCell(row, static_cast<cIGZBuffer *>(icon->mObject), 0, false);
    }
    if (mListBox->GetRowCount() != 0) mListBox->Sort();
}

void __fastcall cTSWinSimListBoxAdapters::SetPerson(cTSWinSimListBox *self, void *, cITSPerson *person)
{
    self->SetPerson(person);
}

void __fastcall cTSWinSimListBoxAdapters::SetIds(cTSWinSimListBox *self, void *, const std::set<int32_t> *ids, bool refresh)
{
    self->SetIds(ids, refresh);
}

uint32_t __fastcall cTSWinSimListBoxAdapters::GetSelectedNeighborId(cTSWinSimListBox *self)
{
    return self->GetSelectedNeighborId();
}

void __fastcall cTSWinSimListBoxAdapters::Refresh(cTSWinSimListBox *self) { self->Refresh(); }

// ── cTSWinLearnedBehaviorsListBox ───────────────────────────────────────────

cTSWinLearnedBehaviorsListBox::cTSWinLearnedBehaviorsListBox(cITSWinListBox *listBox)
    : cTSUIWinListBox(listBox)
    , cTSUISimCtrl()
    , mTypeMask(0xffffffffu)
{
}

cTSWinLearnedBehaviorsListBox::~cTSWinLearnedBehaviorsListBox()
{
    // cTSUIWinListBox has no virtual dtor; release mListBox explicitly here.
    // cTSUISimCtrl::~cTSUISimCtrl() runs automatically and releases mSim.
    if (mListBox) mListBox->Release();
}

bool cTSWinLearnedBehaviorsListBox::Init(cTSUIPropertyTable *props)
{
    if (!cTSUIWinListBox::Init(props)) return false;
    GetNumericProperty(props, kKeyLearnedBehaviorsMask, &mTypeMask);
    cIGZWin *win = mListBox->AsIGZWin();
    uint32_t winW = static_cast<uint32_t>(win->GetWidth());
    mListBox->AddColumn(winW);
    mListBox->AddSortCriterion(0, true, nullptr);
    return true;
}

cIGZUnknown *cTSWinLearnedBehaviorsListBox::QueryBehaviorListA()
{
    return cTSWinLearnedBehaviorsListBoxAdapters::QueryBehaviorListA(static_cast<cTSUISimCtrl *>(this), nullptr);
}

cIGZUnknown *cTSWinLearnedBehaviorsListBox::QueryBehaviorListB()
{
    return cTSWinLearnedBehaviorsListBoxAdapters::QueryBehaviorListB(static_cast<cTSUISimCtrl *>(this), nullptr);
}

cITSPerson *PersonOf(cTSUISimCtrl *control)
{
    return static_cast<cITSPerson *>(cTSWinLearnedBehaviorsListBoxAdapters::QueryBehaviorListB(control, nullptr));
}

cITSNeighbor *NeighborOf(cTSUISimCtrl *control)
{
    return static_cast<cITSNeighbor *>(cTSWinLearnedBehaviorsListBoxAdapters::QueryBehaviorListA(control, nullptr));
}

void cTSWinLearnedBehaviorsListBox::Refresh()
{
    if (!mListBox) return;

    // Determine sort order and populate a service vector.
    int32_t order = (mTypeMask & 2) ? 1000 : -1000;
    ServiceRefVector vec{nullptr, nullptr, nullptr};

    // Try interface B (slot 162 = offset 0x288), fallback to A (slot 50 = offset 0xc8 = 200).
    using ServiceFn = void(__fastcall *)(void *, void *, ServiceRefVector *, uint32_t, int32_t);
    cIGZUnknown *service = QueryBehaviorListB();
    if (service) {
        void *vptr; memcpy(&vptr, service, sizeof(void *));
        auto fn = reinterpret_cast<ServiceFn>(static_cast<void **>(vptr)[0x288 / 4]);
        fn(service, nullptr, &vec, mTypeMask, order);
    } else {
        service = QueryBehaviorListA();
        if (service) {
            void *vptr; memcpy(&vptr, service, sizeof(void *));
            auto fn = reinterpret_cast<ServiceFn>(static_cast<void **>(vptr)[200 / 4]);
            fn(service, nullptr, &vec, mTypeMask, order);
        }
    }

    uint32_t newCount = vec.Size();
    uint32_t oldCount = mListBox->GetRowCount();
    bool changed = (newCount != oldCount);
    if (changed)
        mListBox->ClearRows(true);

    uint32_t rowIndex = 0;
    // GetBehaviorName: slot 7 at byte offset 0x1c.
    // GetKey: slot 3 at byte offset 0x0c.
    using GetNameFn = void(__fastcall *)(void *, void *, cIGZString *, uint32_t);
    using GetKeyFn = uint32_t(__fastcall *)(void *, void *);
    for (void **it = vec.mFirst; it != vec.mLast; ++it) {
        void *behavior = *it;
        if (!behavior) continue;

        cRZString name;
        { void *vptr; memcpy(&vptr, behavior, sizeof(void *));
          auto getName = reinterpret_cast<GetNameFn>(static_cast<void **>(vptr)[0x1c / 4]);
          getName(behavior, nullptr, name.AsInterface(), 0); }

        if (newCount == oldCount) {
            cRZString cellText;
            mListBox->GetCellText(rowIndex, 0, cellText.AsInterface());
            if (name.mString != cellText.mString) {
                mListBox->SetCellText(rowIndex, 0, name.AsInterface());
                changed = true;
            }
        } else {
            void *vptr; memcpy(&vptr, behavior, sizeof(void *));
            auto getKey = reinterpret_cast<GetKeyFn>(static_cast<void **>(vptr)[0x0c / 4]);
            uint32_t key = getKey(behavior, nullptr);
            mListBox->AddTextRow(name.AsInterface(), nullptr, 0, key);
        }
        ++rowIndex;
    }

    if (changed && !IsListBoxEmpty())
        mListBox->Sort();

    vec.ReleaseAndFree();
}

cTSWinLearnedBehaviorsListBox *__fastcall
cTSWinLearnedBehaviorsListBoxAdapters::Ctor(cTSWinLearnedBehaviorsListBox *self, void *,
                                            cITSWinListBox *listBox)
{
    return new (self) cTSWinLearnedBehaviorsListBox(listBox);
}

void __fastcall cTSWinLearnedBehaviorsListBoxAdapters::Dtor(cTSWinLearnedBehaviorsListBox *self,
                                                            void *)
{
    self->cTSWinLearnedBehaviorsListBox::~cTSWinLearnedBehaviorsListBox();
}

bool __fastcall cTSWinLearnedBehaviorsListBoxAdapters::Init(cTSWinLearnedBehaviorsListBox *self,
                                                            void *, cTSUIPropertyTable *props)
{
    return self->cTSWinLearnedBehaviorsListBox::Init(props);
}

void *__fastcall cTSWinLearnedBehaviorsListBoxAdapters::DeletingDtor(
    cTSWinLearnedBehaviorsListBox *self, void *, uint32_t flags)
{
    self->cTSWinLearnedBehaviorsListBox::~cTSWinLearnedBehaviorsListBox();
    if (flags & 1) ::operator delete(self, sizeof(cTSWinLearnedBehaviorsListBox));
    return self;
}

// Refresh is hooked at 0x7d5e5c. Unlike the DeletingDtor (which has an adjustor thunk in the vtable
// that pre-adjusts to the full object), the Refresh vtable entry calls 0x7d5e5c directly with the
// cTSUISimCtrl sub-object pointer (full+8). Subtract 8 to recover the full object.
void __fastcall cTSWinLearnedBehaviorsListBoxAdapters::Refresh(cTSUISimCtrl *self, void *)
{
    reinterpret_cast<cTSWinLearnedBehaviorsListBox *>(reinterpret_cast<char *>(self) - 8)
        ->cTSWinLearnedBehaviorsListBox::Refresh();
}

// 0x7d4eaa and 0x7d4ef6 are cTSUISimCtrl methods: ecx is cTSUISimCtrl* (mSim is at [ecx + 4]).
cIGZUnknown *__fastcall
cTSWinLearnedBehaviorsListBoxAdapters::QueryBehaviorListA(cTSUISimCtrl *self, void *)
{
    if (!self->mSim.mObject) return nullptr;
    void *raw = nullptr;
    static_cast<cIGZUnknown *>(self->mSim.mObject)->QueryInterface(0x3b43bf8a, &raw);
    auto *result = static_cast<cIGZUnknown *>(raw);
    if (result) result->Release();
    return result;
}

cIGZUnknown *__fastcall
cTSWinLearnedBehaviorsListBoxAdapters::QueryBehaviorListB(cTSUISimCtrl *self, void *)
{
    if (!self->mSim.mObject) return nullptr;
    void *raw = nullptr;
    static_cast<cIGZUnknown *>(self->mSim.mObject)->QueryInterface(0x5a69d3d5, &raw);
    auto *result = static_cast<cIGZUnknown *>(raw);
    if (result) result->Release();
    return result;
}

void __fastcall cTSWinLearnedBehaviorsListBoxAdapters::FreeLocalServiceRefVector(
    ServiceRefVector *self, void *)
{
    self->ReleaseAndFree();
}
