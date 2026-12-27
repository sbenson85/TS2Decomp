#include "ui/cTSWinPieMenu.h"

#include "game/game.h"
#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cGZUIScriptService.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZWinText.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/SoundProbe.h"
#include "ifaces/cIChoreoQueue.h"
#include "ifaces/cIGZVariant.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSWinPersonHead.h"
#include "ifaces/cITSWinSceneDBShape.h"
#include "ifaces/cTSObject.h"
#include "misc/HexParse.h"
#include "misc/Quaternion.h"
#include "rz/MiscHelpersA.h"
#include "rz/MiscHelpersB.h"
#include "rz/RZTextParse.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZVariant.h"
#include "simantics/cTSInteraction.h"
#include "simantics/cTSTreeTableEntry.h"
#include "ts/cTSString.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinFlatRect.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIScriptServiceRefs.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <vector>

#pragma comment(linker, "/alternatename:_ts2_cPieMenuItemWinProc_vftable=??_7cPieMenuItemWinProc@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinPieMenu_vftable=??_7cTSWinPieMenu@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinPieMenu_face_vftable=??_7cTSWinPieMenu@@6BcITSWinPieMenu@@@")

extern "C" const OwnedVTable ts2_cPieMenuItemWinProc_vftable;
extern "C" const OwnedVTable ts2_cTSWinPieMenu_vftable;
extern "C" const OwnedVTable ts2_cTSWinPieMenu_face_vftable;

namespace {

// Minimal typed views matching cTSPersonSlice11.cpp's ObjectModuleGroupView pattern: avoids renaming
// vf32_cITSPerson / vf79_GscObjectTable in generated ifaces/ while standalone/ overrides those names directly.
class PersonPieMenuView : public padslots::PadAfter<cIGZUnknown, 29> {
public:
    virtual uint32_t GetUnidentified492Bit1() = 0; // cITSPerson slot 32 (+0x80, 0x51c160)
};

// Site 0x5c83a5 (db/indirect-calls.jsonl, certain) dispatches on cIEdithObjectModule -> cEdithObjectModule::vf79.
class EdithObjectModulePieMenuView : public padslots::PadAfter<cIGZUnknown, 76> {
public:
    virtual bool UnidentifiedSlot79() = 0; // cIEdithObjectModule slot 79 (+0x13c, 0x428760)
};

constexpr float kPi = 3.1415927f;
constexpr float kTwoPi = 6.2831855f;

// Idle expression animations played on the Sim head window (internal resource names, 0x1018bb0..0x1018cf0).
constexpr const char *kAdultIdleAnims[6] = {
    "a-expressions-pieMenu-loop-stayinAlive-A_anim",
    "a-expressions-pieMenu-loop-stayinAlive-B_anim",
    "a-expressions-pieMenu-loop-stayinAlive-C_anim",
    "a-expressions-pieMenu-loop-stayinAlive-D_anim",
    "a-expressions-pieMenu-loop-stayinAlive-E_anim",
    "a-expressions-pieMenu-loop-stayinAlive-F_anim",
};
constexpr const char *kChildIdleAnims[6] = {
    "p-expressions-pieMenu-loop-stayinAlive-A_anim",
    "p-expressions-pieMenu-loop-stayinAlive-B_anim",
    "p-expressions-pieMenu-loop-stayinAlive-C_anim",
    "p-expressions-pieMenu-loop-stayinAlive-D_anim",
    "p-expressions-pieMenu-loop-stayinAlive-E_anim",
    "p-expressions-pieMenu-loop-stayinAlive-F_anim",
};
constexpr const char *kZombieIdleAnims[2] = {
    "a-expressions-pieMenu-loop-zombieA_anim",
    "a-expressions-pieMenu-loop-zombieB_anim",
};
constexpr const char *kVampireIdleAnims[2] = {
    "a-expressions-pieMenu-loop-vampireA_anim",
    "a-expressions-pieMenu-loop-vampireB_anim",
};
constexpr const char *kEmoteAnims[2] = {
    "a-face-nuExpressions-disgust_anim",
    "a-face-nuExpressions-surprise_anim",
};

// Per-sector (placements 1..8) anchor offsets from 0x1018d20..0x1018d5c.
struct SectorOffset {
    int32_t dx;
    int32_t dy;
};
constexpr SectorOffset kSectorOffsets[8] = {
    {17, 48}, {14, 26}, {14, 21}, {14, 16}, {17, 21}, {14, 16}, {14, 21}, {14, 26},
};

// Local cTSUIPropertyTable helpers (0x744... are shared across UI classes; implemented inline here without hooking).
bool HasProp(const cTSUIPropertyTable &table, const char *key)
{
    return key != nullptr && table.mProperties.find(key) != table.mProperties.end();
}

const char *GetPropString(const cTSUIPropertyTable &table, const char *key)
{
    if (!key) return nullptr;
    const auto it = table.mProperties.find(key);
    if (it == table.mProperties.end()) return nullptr;
    return it->second.ToChar();
}

bool GetPropBool(const cTSUIPropertyTable &table, const char *key)
{
    const char *const text = GetPropString(table, key);
    return text != nullptr && _stricmp(text, "true") == 0;
}

int32_t GetPropInt(const cTSUIPropertyTable &table, const char *key)
{
    const char *const text = GetPropString(table, key);
    return text ? std::atoi(text) : 0;
}

float GetPropFloat(const cTSUIPropertyTable &table, const char *key)
{
    const char *const text = GetPropString(table, key);
    return text ? static_cast<float>(rztext::ParseDouble(text)) : 0.0f;
}

uint32_t GetPropUint(const cTSUIPropertyTable &table, const char *key, bool hex)
{
    const char *const text = GetPropString(table, key);
    if (!text) return 0;
    return hex ? hexparse::ParseHex32(text) : static_cast<uint32_t>(std::atoi(text));
}

bool GetPropColor(const cTSUIPropertyTable &table, const char *key, uint32_t *outColor)
{
    const char *const text = GetPropString(table, key);
    if (!text) return false;
    cRZString remaining(text);
    cRZString rTok;
    cRZString gTok;
    remaining.SplitAt(',', rTok);
    remaining.SplitAt(',', gTok);
    const uint32_t r = static_cast<uint8_t>(std::atoi(rTok.ToChar()));
    const uint32_t g = static_cast<uint8_t>(std::atoi(gTok.ToChar()));
    const uint32_t b = static_cast<uint8_t>(std::atoi(remaining.ToChar()));
    *outColor = (*outColor & 0xff000000u) | (r << 16) | (g << 8) | b;
    return true;
}

// 0x74499a: VisitChildren callback parsing "key=value" captions into a cTSUIPropertyTable.
bool __cdecl PropertyChildVisitor(cIGZWin *, uint32_t, void *childPtr, void *context)
{
    if (!childPtr || !context) return false;
    auto *const child = static_cast<ifaces::cIGZWin *>(childPtr);
    auto *const table = static_cast<cTSUIPropertyTable *>(context);
    cRZString caption(*static_cast<const cIGZString *>(child->GetCaption()));
    if (caption.mString.find('=') < caption.mString.size()) {
        cRZString key;
        caption.SplitAt('=', key);
        table->SetProperty(key.ToChar(), caption.ToChar());
    }
    return true;
}

void LoadPropsFromChild(cTSUIPropertyTable &table, cIGZWin *root, uint32_t childId)
{
    if (!root) return;
    if (ifaces::cIGZWin *const bag = root->GetChildWindowFromIDRecursive(childId)) {
        bag->VisitChildren(cIGZWin::kIid, reinterpret_cast<void *>(&PropertyChildVisitor), &table);
    }
}

// Equivalent of 0x1ad555 (cRZString::SplitOff) for "/": returns empty string when '/' is absent.
cRZString SplitOffSlash(cRZString &str)
{
    cRZString out;
    const size_t pos = str.mString.find('/');
    if (pos == std::string::npos) return out;
    out.mString.assign(str.mString, 0, pos);
    str.mString.erase(0, pos + 1);
    return out;
}

// Equivalent of 0x5c8b6d: inclusive point-in-rectangle hit test.
bool RectContainsInclusive(const cGZRect &rect, int32_t x, int32_t y)
{
    return x >= rect.left && y >= rect.top && x <= rect.right && y <= rect.bottom;
}

// Equivalent of 0x5c9060: bounding union of two rectangles.
void UnionRectInto(cGZRect &dst, const cGZRect &a, const int32_t *b)
{
    dst.left = a.left < b[0] ? a.left : b[0];
    dst.top = a.top < b[1] ? a.top : b[1];
    dst.right = a.right > b[2] ? a.right : b[2];
    dst.bottom = a.bottom > b[3] ? a.bottom : b[3];
}

void PlayPieMenuSound(uint32_t soundKey)
{
    if (void *const probe = GetCachedSoundProbe()) {
        As<ifaces::SoundProbe>(probe)->PostSoundCommand(1u, soundKey, 0u, 0u, 0u);
    }
}

cRZString LoadMoreLabel()
{
    static constexpr uint16_t kMoreTable = 171;
    static constexpr uint16_t kMoreEntry = 25;
    cTSString more;
    more.Construct(kMoreTable, kMoreEntry, 0x7fa7dc7cu, cTSString::kStringTableType);
    cRZString result(more.mString);
    more.Destruct();
    return result;
}

} // namespace

// --- cPieMenuItemWinProc ---

const void *cPieMenuItemWinProc::OwnVTable() { return &ts2_cPieMenuItemWinProc_vftable; }

// 0x5c80d9
bool cPieMenuItemWinProc::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    return As<ifaces::cIGZWin>(window->GetParent())->DoMessage(message) != 0;
}

// 0x5c80a4
bool cPieMenuItemWinProc::HandlesMessage(ifaces::cIGZWin *window, uint32_t id, uint32_t p1, uint32_t p2, uint32_t p3)
{
    WindowMessage msg{id, static_cast<int32_t>(p1), static_cast<int32_t>(p2), p3};
    return As<ifaces::cIGZWin>(window->GetParent())->DoMessage(&msg) != 0;
}

// --- PieMenuItem ---

// 0x5c7595
PieMenuItem::PieMenuItem(const cIGZString &label, const cIGZString &remainingPath, const cIGZString &fullPath,
                         uint32_t imagePrefix, uint32_t emoteType, int32_t id, uint16_t iconMask,
                         cITSInteraction *interaction)
    : mLabel(label), mRemainingPath(remainingPath), mFullPath(fullPath), mId(id), mWindow(nullptr),
      mImagePrefix(imagePrefix), mWindowX(0), mWindowY(0), mPosX(0), mPosY(0), mPlacement(0), mEmoteType(emoteType),
      mInteraction(interaction), mIconMask(iconMask)
{
}

// --- cTSWinPieMenu ---

const void *cTSWinPieMenu::OwnVTable() { return &ts2_cTSWinPieMenu_vftable; }
const void *cTSWinPieMenu::OwnFaceVTable() { return &ts2_cTSWinPieMenu_face_vftable; }

// 0x5c80ff: COM factory (returns the +0xf8 cITSWinPieMenu face).
cITSWinPieMenu *__cdecl cTSWinPieMenu::Create() { return new cTSWinPieMenu(); }

// 0x5c7668
cTSWinPieMenu::cTSWinPieMenu()
{
    // DEVIATION(init): 0x5c7668 leaves mFontId, mTextColor*, mUnidentified21C/22C uninitialised; zero-initialised here.
    mRandom.Construct(UINT32_MAX);
    mCenterItem.mId = kItemCenter;
    mCenterItem.mImagePrefix = kPrefixPrimary;
    mCenterItem.mEmoteType = 3;
    mCenterItem.mInteraction = nullptr;
    mCenterItem.mIconMask = 0;
}

// 0x5c7877 (deleting: 0x5c7986)
cTSWinPieMenu::~cTSWinPieMenu() noexcept = default;

// 0x5c8b96 (thunk 0x5c8bce)
bool cTSWinPieMenu::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cITSWinPieMenu::kIID) {
        if (!ppv) return false;
        *ppv = static_cast<cITSWinPieMenu *>(this);
        AddRef();
        return true;
    }
    if (riid == 1u || riid == cIGZWin::kIid || riid == cIGZMessageTarget::kIid) {
        *ppv = static_cast<cGZWin *>(this);
        AddRef();
        return true;
    }
    return false;
}

// 0x5c8058
bool cTSWinPieMenu::DoMessage(cGZMessage *message)
{
    if (message->mId == 3 && message->mData1 == kModalMore) {
        auto *const winMgr = GetWinMgr();
        auto x = static_cast<int32_t>(message->mNumber);
        auto y = static_cast<int32_t>(message->mData3);
        winMgr->ScaleUp(&x, &y);
        winMgr->SetCursorPos(x, y);
        return true;
    }
    return cGZWin::DoMessage(message);
}

// Folded 0x1477b0 over cGZWin::ContainsScreenPoint (0x931a81): modal pie menu captures clicks anywhere on screen.
bool cTSWinPieMenu::ContainsScreenPoint(int32_t, int32_t) { return true; }

// 0x5c88ac
bool cTSWinPieMenu::IsDisabledItemId(int32_t itemId)
{
    return itemId == kItemDisabledFlag12 || itemId == kItemDisabledFlag13;
}

// 0x5c7c8a
void cTSWinPieMenu::CollectLeafItems(const PieMenuItem &item, std::list<PieMenuItem> &out)
{
    if (item.mChildren.empty()) {
        out.push_back(item);
        return;
    }
    for (const PieMenuItem &child : item.mChildren) {
        CollectLeafItems(child, out);
    }
}

// 0x5ca4b1
cIGZWin *cTSWinPieMenu::GetHeadWindow()
{
    if (!mHeadWin) {
        mHeadWin.Assign(static_cast<cIGZWin *>(mScriptSet->GetWindowAt(0)));
    }
    return mHeadWin.Get();
}

// 0x5ca38a
void cTSWinPieMenu::EndModalWithMessage(uint32_t msgId)
{
    ServiceCallWithHeld(static_cast<cGZWin *>(this), msgId);
}

// 0x5c8bed
bool cTSWinPieMenu::SetCenter(int32_t x, int32_t y)
{
    mCenterX = x;
    mCenterY = y;
    return true;
}

// 0x5c8f93
bool cTSWinPieMenu::SetHeadSize(int32_t width, int32_t height)
{
    mHeadWidth = width;
    mHeadHeight = height;
    return true;
}

// 0x5c8f7a
bool cTSWinPieMenu::SetHeadCenter(int32_t x, int32_t y)
{
    mHeadCenterX = x;
    mHeadCenterY = y;
    return true;
}

// 0x5c8fbb
bool cTSWinPieMenu::SetCenterItem(const cIGZString *title, uint32_t imagePrefix, cITSInteraction *interaction,
                                  uint16_t iconMask)
{
    const cRZString copy(*title);
    mTitle.mString = copy.mString;
    mCenterItem.mImagePrefix = imagePrefix;
    mCenterItem.mInteraction = interaction;
    mCenterItem.mIconMask = iconMask;
    return true;
}

// 0x5c80f0
bool cTSWinPieMenu::SetAnimateHead(bool animate)
{
    mAnimateHead = animate;
    return true;
}

// 0x5c8fac
bool cTSWinPieMenu::SetIsMoreSubMenu(bool isMore)
{
    mIsMoreSubMenu = isMore;
    return true;
}

// Folded 0x5c8be0
void cTSWinPieMenu::SetNestDepth(uint32_t depth) { mNestDepth = depth; }

// 0x5c9023
bool cTSWinPieMenu::Teardown()
{
    mScriptSet = nullptr;
    mHeadWin = nullptr;
    mFont = nullptr;
    mItemMap.clear();
    return cGZWin::Teardown();
}

// 0x5c8148
bool cTSWinPieMenu::OnKeyDown(uint32_t key, uint32_t)
{
    if (key == 9) {
        EndModalWithMessage(kModalMore);
        return true;
    }
    if (key == 0x10) return true;
    EndModalWithMessage(kModalCancel);
    return true;
}

// 0x5c816c
bool cTSWinPieMenu::OnMouseDown(int32_t, int32_t, uint32_t)
{
    if (mSelectedItemId == kItemNone) {
        EndModalWithMessage(kModalCancel);
    } else {
        mMouseDownInItem = true;
    }
    return true;
}

// 0x5c818d
bool cTSWinPieMenu::OnMouseDownR(int32_t, int32_t, uint32_t)
{
    EndModalWithMessage(kModalCancel);
    return true;
}

// 0x5c819c
bool cTSWinPieMenu::OnMouseUp(int32_t, int32_t, uint32_t)
{
    if (mGestureDragActive) {
        if (mSelectedItemId > 0) {
            PlayPieMenuSound(PieMenuSecondarySoundKey());
            EndModalWithMessage(kModalSelect);
        }
        mGestureDragActive = false;
    } else if (mMouseDownInItem) {
        uint32_t modalMsg = 0;
        if (mSelectedItemId == kItemNone) {
            modalMsg = kModalCancel;
        } else if (mSelectedItemId == kItemCenter) {
            PlayPieMenuSound(PieMenuSecondarySoundKey());
            modalMsg = kModalBack;
        } else if (mSelectedItemId == kItemMore) {
            PlayPieMenuSound(PieMenuSecondarySoundKey());
            modalMsg = kModalMore;
        } else if (!IsDisabledItemId(mSelectedItemId)) {
            PlayPieMenuSound(PieMenuSecondarySoundKey());
            modalMsg = kModalSelect;
        }
        if (modalMsg != 0) EndModalWithMessage(modalMsg);
    }
    mMouseDownInItem = false;
    return true;
}

// 0x5c82af
bool cTSWinPieMenu::OnTick(uint32_t)
{
    cITSGlobals *const globals = TSGlobals();
    auto *const objectTable = globals ? As<ifaces::GscObjectTable>(globals->GetObjectTable()) : nullptr;

    bool cancel = false;
    if (mTargetObjectId != 0) {
        auto *const obj = objectTable ? As<ifaces::cTSObject>(objectTable->FindObject(mTargetObjectId)) : nullptr;
        if (!obj) {
            cancel = true;
        } else {
            const bool busy = obj->IsBusy(0) != 0;
            const bool available = obj->IsAvailable() != 0;
            if (!available || busy) cancel = true;
        }
    }

    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (!cancel && toolbar && toolbar->PanelMode() != 2) cancel = true;

    if (!cancel) {
        {
            cRZAutoRefCount<ifaces::cITSPerson> person;
            if (mPerson && mPerson->QueryInterface(kPersonIid, person.AsPPVoid())) {
                const bool autoEnabled = person->IsAutonomyEnabled() != 0;
                const bool bit1 =
                    autoEnabled &&
                    (static_cast<uint8_t>(As<PersonPieMenuView>(person.Get())->GetUnidentified492Bit1()) != 0);
                if (!autoEnabled || bit1) cancel = true;
            }
        }
        if (!cancel && objectTable && As<EdithObjectModulePieMenuView>(objectTable)->UnidentifiedSlot79()) {
            cancel = true;
        }
    }

    if (cancel) EndModalWithMessage(kModalCancel);
    return true;
}

// 0x5c9108
void cTSWinPieMenu::PlayIdleAnim()
{
    if (!mPerson) return;
    cRZAutoRefCount<cIGZUnknown> shapeRef;
    if (!GetChildInterface(kHeadChildId, kSceneDBShapeIid, shapeRef.AsPPVoid())) return;
    auto *const shape = As<ifaces::cITSWinSceneDBShape>(shapeRef.Get());

    auto *const queue = As<ifaces::cIChoreoQueue>(shape->GetAnimatable());
    cRZAutoRefCount<ifaces::cITSPerson> person;
    if (!mAnimateHead || !mPerson->QueryInterface(kPersonIid, person.AsPPVoid())) return;

    const char *animName = nullptr;
    const auto age = static_cast<int16_t>(person->GetPersonData(0x3a, 1));
    if (age < 3) {
        animName = kChildIdleAnims[mRandom.RandomUint32Uniform(6)];
    } else {
        // DEVIATION(dead): 0x5c9108 calls GetPersonData(0x54, 1) twice (once per occult bit check); read once here.
        const uint16_t occultFlags = person->GetPersonData(0x54, 1);
        if ((occultFlags & 1u) != 0) {
            animName = kZombieIdleAnims[mRandom.RandomUint32Uniform(2)];
        } else if ((occultFlags & 4u) != 0) {
            animName = kVampireIdleAnims[mRandom.RandomUint32Uniform(2)];
        } else {
            animName = kAdultIdleAnims[mRandom.RandomUint32Uniform(6)];
        }
    }

    if (animName && queue && queue->RequestCount() == 1) {
        cRZString name(animName);
        shape->PlayAnimation(&name, 1, 1, 1.0f);
    }
}

// 0x5c83ce
bool cTSWinPieMenu::Draw()
{
    if (mSelectedItemId != kItemNone) {
        const auto it = mItemMap.find(mSelectedItemId);
        if (it == mItemMap.end()) return true;
        if (it->second->mEmoteType != 3) return true;
    }
    PlayIdleAnim();
    return true;
}

// 0x5c929e (uses mItemMap::operator[] 0x5c7372 as original does; likewise 0x5ca4d6, 0x5cac80, 0x5c7ccf).
bool cTSWinPieMenu::IsPointInItemWindow(int32_t itemId, int32_t x, int32_t y)
{
    PieMenuItem *const item = mItemMap[itemId];
    if (!item) return false;
    cIGZWin *const win = item->mWindow;
    ifaces::cIGZWin *const hit = win->FindActiveWindowAt(x, y);
    return hit != nullptr && hit != As<ifaces::cIGZWin>(win);
}

// 0x5ca4d6
void cTSWinPieMenu::UnhighlightItem(int32_t itemId)
{
    if (itemId == kItemNone || IsDisabledItemId(itemId) || itemId == kItemCenter) return;

    PieMenuItem *const item = mItemMap[itemId];
    cRZAutoRefCount<ifaces::cIGZWin> hlWin(item->mWindow->GetChildWindowFromID(1));
    cRZAutoRefCount<ifaces::cIGZWin> normWin(item->mWindow->GetChildWindowFromID(2));
    cRZAutoRefCount<cIGZWinText> textWin;
    if (item->mWindow->GetChildInterfaceRecursive(kItemTextChildId, cIGZWinText::kIID, textWin.AsPPVoid())) {
        textWin->SetTextColor(mTextColorNormal);
    }
    hlWin->SetFlag(1u, 0u);
    normWin->SetFlag(1u, 1u);

    if (mAnimateHead && mSelectedItemId < 0 && item->mEmoteType != 3) {
        cRZAutoRefCount<cIGZUnknown> shapeRef;
        if (GetChildInterface(kHeadChildId, kSceneDBShapeIid, shapeRef.AsPPVoid())) {
            As<ifaces::cITSWinSceneDBShape>(shapeRef.Get())->StopAnimations();
        }
    }
}

// 0x5cac80
void cTSWinPieMenu::HighlightItem(int32_t itemId)
{
    if (itemId == kItemNone || IsDisabledItemId(itemId) || itemId == kItemCenter) return;

    PieMenuItem *const item = mItemMap[itemId];
    cRZAutoRefCount<ifaces::cIGZWin> hlWin(item->mWindow->GetChildWindowFromID(1));
    cRZAutoRefCount<ifaces::cIGZWin> normWin(item->mWindow->GetChildWindowFromID(2));
    cRZAutoRefCount<cIGZWinText> textWin;
    if (item->mWindow->GetChildInterfaceRecursive(kItemTextChildId, cIGZWinText::kIID, textWin.AsPPVoid())) {
        textWin->SetTextColor(mTextColorHighlighted);
    }
    hlWin->SetFlag(1u, 1u);
    normWin->SetFlag(1u, 0u);

    if (mAnimateHead) {
        cRZAutoRefCount<cIGZUnknown> shapeRef;
        if (GetChildInterface(kHeadChildId, kSceneDBShapeIid, shapeRef.AsPPVoid())) {
            auto *const shape = As<ifaces::cITSWinSceneDBShape>(shapeRef.Get());
            if (item->mEmoteType == 3) {
                PlayIdleAnim();
            } else {
                shape->StopAnimations();
                cRZString anim(kEmoteAnims[item->mEmoteType]);
                shape->PlayAnimation(&anim, 1, 1, 1.0f);
            }
        }
    }
}

// 0x5c88c0
bool cTSWinPieMenu::RouteMouseMessage(WindowMessage *message)
{
    if (message->id != 0xd) return cGZWin::RouteMouseMessage(message);

    const uint16_t modifiers = static_cast<uint16_t>(message->param3 >> 16);
    int32_t x = static_cast<int32_t>(message->param1);
    int32_t y = static_cast<int32_t>(message->param2);

    int32_t scaledX = x;
    int32_t scaledY = y;
    GetWinMgr()->ScaleUp(&scaledX, &scaledY);
    mGestureDragActive = ((modifiers & 0x10u) != 0) && mOrigCenterX != scaledX && mOrigCenterY != scaledY;

    const int32_t prevSelected = mSelectedItemId;
    mSelectedItemId = kItemNone;

    mParent->ScreenToWindow(&x, &y);
    const int32_t relX = x - mCenterX;
    const int32_t relY = y - mCenterY;

    cRZAutoRefCount<cIGZUnknown> headRef;
    GetChildInterface(kHeadChildId, kPersonHeadIid, headRef.AsPPVoid());
    auto *const head = As<ifaces::cITSWinPersonHead>(headRef.Get());

    const int32_t *const area = GetAreaPtr();
    const cGZRect cancelBounds{area[0] - mCancelBoundary, area[1] - mCancelBoundary, area[2] + mCancelBoundary,
                               area[3] + mCancelBoundary};
    if (!RectContainsInclusive(cancelBounds, x, y)) {
        UnhighlightItem(prevSelected);
        const int32_t *const headRect = head->AsWin()->GetScreenAreaPtr();
        head->SetLookAtPoint((headRect[2] - headRect[0]) / 2 + headRect[0],
                             (headRect[3] - headRect[1]) / 2 + headRect[1]);
        return true;
    }

    head->SetLookAtPoint(-1, -1);
    if (IsPointInItemWindow(mCenterItem.mId, x, y)) {
        mSelectedItemId = mCenterItem.mId;
        UnhighlightItem(prevSelected);
        return true;
    }

    if (relX * relX + relY * relY > mGesturePickBoundary * mGesturePickBoundary) {
        const int32_t shiftX = mCenterX - mOrigCenterX;
        const int32_t shiftY = mCenterY - mOrigCenterY;
        int32_t bestDot = 0;
        for (const PieMenuItem &item : mItems) {
            if (IsPointInItemWindow(item.mId, x, y)) {
                mSelectedItemId = item.mId;
                break;
            }
            const int32_t dot = (item.mPosY - mCenterY + shiftY) * relY + (item.mPosX - mCenterX + shiftX) * relX;
            if (dot > bestDot) {
                bestDot = dot;
                mSelectedItemId = item.mId;
            }
        }
    }

    if (mSelectedItemId != prevSelected) {
        HighlightItem(mSelectedItemId);
        UnhighlightItem(prevSelected);
    }
    return cGZWin::RouteMouseMessage(message);
}

// 0x5c79a8
bool cTSWinPieMenu::AddItem(int32_t itemId, const cIGZString *path, uint32_t imagePrefix, cITSInteraction *interaction)
{
    uint32_t emoteType = 3;
    if (GetPropBool(mProps, "kEnableItemAnimations")) {
        if (interaction && interaction->GetTableEntry()) {
            const uint32_t animType = static_cast<cITSTreeTableEntry *>(interaction->GetTableEntry())->GetFacialAnimType();
            if (animType < 2) emoteType = animType;
        }
    }

    std::list<PieMenuItem> *targetList = &mItems;
    bool isOverflow = false;
    if (mItems.size() >= 12) {
        targetList = &mOverflowItems;
        isOverflow = true;
        cRZString probe(*path);
        const cRZString category = SplitOffSlash(probe);
        if (!category.IsEmpty()) {
            for (const PieMenuItem &existing : mItems) {
                if (existing.mLabel.mString == category.mString) {
                    targetList = &mItems;
                    isOverflow = false;
                    break;
                }
            }
        }
    }

    cRZString remaining(*path);
    if (itemId != kItemMore && interaction) {
        if (interaction->GetFlag12()) {
            itemId = kItemDisabledFlag12;
        } else if (interaction->GetFlag13() && remaining.Find("/", 0, true) == -1) {
            itemId = kItemDisabledFlag13;
        }
    }

    if (!isOverflow) {
        const cRZString category = SplitOffSlash(remaining);
        if (!category.IsEmpty()) {
            bool found = false;
            for (PieMenuItem &existing : *targetList) {
                if (existing.mLabel.mString == category.mString) {
                    if (itemId != kItemDisabledFlag12 && IsDisabledItemId(existing.mId)) {
                        existing.mId = itemId;
                    }
                    if (interaction) {
                        existing.mIconMask |= static_cast<uint16_t>(interaction->GetWord32());
                    }
                    targetList = &existing.mChildren;
                    found = true;
                    break;
                }
            }
            if (!found) {
                const uint16_t mask = interaction ? static_cast<uint16_t>(interaction->GetWord32()) : 0;
                targetList->emplace_back(category, remaining, *path, imagePrefix, emoteType, itemId, mask, interaction);
                targetList = &targetList->back().mChildren;
            }
        }
    }

    const uint16_t leafMask = interaction ? static_cast<uint16_t>(interaction->GetWord32()) : 0;
    targetList->emplace_back(remaining, remaining, *path, imagePrefix, emoteType, itemId, leafMask, interaction);
    return true;
}

// 0x5c8c00
bool cTSWinPieMenu::SetPerson(cIGZUnknown *person)
{
    mPerson.Assign(person);
    cRZAutoRefCount<cIGZUnknown> headRef;
    cRZAutoRefCount<cIGZUnknown> shapeRef;
    GetChildInterface(kHeadChildId, kPersonHeadIid, headRef.AsPPVoid());
    GetChildInterface(kHeadChildId, kSceneDBShapeIid, shapeRef.AsPPVoid());

    if (headRef && shapeRef && mPerson) {
        auto *const head = As<ifaces::cITSWinPersonHead>(headRef.Get());
        auto *const shape = As<ifaces::cITSWinSceneDBShape>(shapeRef.Get());
        shape->LoadLighting(const_cast<char *>("UIPieMenu"));
        shape->SetLightingId(0);
        head->SetPerson(mPerson.Get(), 0);

        cRZAutoRefCount<ifaces::cITSPerson> simPerson;
        if (mPerson->QueryInterface(kPersonIid, simPerson.AsPPVoid())) {
            // DEVIATION(dead): 0x5c8c00 calls GetPersonData(0x54, 1) a second time and discards the result; omitted.
            const uint16_t flags = simPerson->GetPersonData(0x54, 1);
            if ((flags & 1u) != 0) {
                math::Quaternion orient{0.0f, 0.0f, 0.0f, 1.0f};
                head->GetHeadOrientation(&orient);

                float tiltAngle = 0.15f;
                if (HasProp(mProps, "kZombieTiltAngle")) {
                    tiltAngle = GetPropFloat(mProps, "kZombieTiltAngle");
                }
                const float half = tiltAngle * 0.5f;
                const float s = static_cast<float>(std::sin(static_cast<double>(half)));
                const float c = static_cast<float>(std::cos(static_cast<double>(half)));
                math::Quaternion tilt{0.0f, 0.0f, s, c};
                orient.PreMultiplyNormalised(&tilt);
                head->SetHeadOrientation(&orient);
            }
        }

        head->SetAnimateHead(true);
        head->SetCameraFov(10.0f);
        float camFactor = GetPropFloat(mProps, "kCameraTranslationFactor");
        if (camFactor == 0.0f) camFactor = 1.0f;
        head->SetCameraTranslationFactor(camFactor);

        if (mHeadWidth != 0 && mHeadHeight != 0) {
            cRZAutoRefCount<ifaces::cIGZWin> headWin(head->AsWin());
            cGZRect area{};
            headWin->GetArea(&area.left);
            const int32_t left = ((area.right - area.left) - mHeadWidth) / 2 + area.left;
            const int32_t top = ((area.bottom - area.top) - mHeadHeight) / 2 + area.top;
            headWin->SetArea(left, top, left + mHeadWidth, top + mHeadHeight);
        }
    }
    return true;
}

// 0x5c944c
bool cTSWinPieMenu::SetItemPartImage(uint32_t imageId, cIGZWinBitmap **outBitmap)
{
    if (imageId == 0) return false;
    void *rawBmp = nullptr;
    GZCOM()->GetClassObject(cIGZWinBitmap::kClassID, cIGZWinBitmap::kIID, &rawBmp);
    *outBitmap = static_cast<cIGZWinBitmap *>(rawBmp);
    cIGZWinBitmap *const bmp = *outBitmap;
    if (!bmp) return false;

    cRZAutoRefCount<cIGZBuffer> img;
    ui_image::LoadUIImageResource(imageId, cIGZBuffer::kIid, img.AsPPVoid(), kImageGroupId);
    static_cast<cIGZWin *>(bmp->GetWindow())->SetFlag(0x800u, 0u);
    static_cast<cIGZWin *>(bmp->GetWindow())->SetFlag(0x4u, 1u);
    bmp->SetFlag(cIGZWinBitmap::kFlagNotify, true);
    bmp->SetFlag(cIGZWinBitmap::kFlagClickThrough, true);
    if (img) {
        static_cast<cIGZWin *>(bmp->GetWindow())
            ->SetAreaRect(reinterpret_cast<cIGZLegacyImage *>(img.Get())->GetRect());
        bmp->SetImage(reinterpret_cast<cIGZLegacyImage *>(img.Get()));
    }
    return true;
}

// 0x5ca267
float cTSWinPieMenu::ComputeAngleStep(int32_t count)
{
    // DEVIATION(dead): 0x5ca267 calls GetHeadWindow()->GetScreenAreaPtr() and discards the result; omitted.
    return static_cast<float>(static_cast<double>(kTwoPi) / static_cast<double>(count));
}

// 0x5ca29e
bool cTSWinPieMenu::PositionItem(PieMenuItem *item, int32_t x, int32_t y, int32_t, int32_t, float angle)
{
    item->mPosX = x;
    item->mPosY = y;
    if (x == mCenterX && y == mCenterY) {
        item->mPlacement = 0;
    } else if (angle == 0.0f) {
        item->mPlacement = 1;
    } else if (angle > 2.8797934f && angle < 3.403392f) {
        item->mPlacement = 5;
    } else if (angle > 0.0f && angle < kPi) {
        if (angle < 0.7853982f) {
            item->mPlacement = 2;
        } else {
            item->mPlacement = angle > 2.3561945f ? 4u : 3u;
        }
    } else if (angle > kPi && angle < 3.926991f) {
        item->mPlacement = 6;
    } else if (angle > 5.4977875f && angle < kTwoPi) {
        item->mPlacement = 8;
    } else {
        item->mPlacement = 7;
    }
    return true;
}

// 0x5c9547
bool cTSWinPieMenu::CreateItemWindow(PieMenuItem *item)
{
    cRZAutoRefCount<cIGZWinGen> container;
    GZCOM()->GetClassObject(cIGZWinGen::kClassID, cIGZWinGen::kIID, container.AsPPVoid());
    container->SetGenFlag(cIGZWinGen::kFlagNoTitleBar, true);
    container->SetGenFlag(cIGZWinGen::kFlagNoOutline, true);
    container->SetGenFlag(cIGZWinGen::kFlagCloseVisible, false);
    container->SetGenFlag(cIGZWinGen::kFlagNoFill, true);
    container->SetGenFlag(cIGZWinGen::kFlagMoveable, false);
    container->SetGenFlag(cIGZWinGen::kFlagDefaultKeys, false);

    cIGZWin *const containerWin = container->GetWindow();
    containerWin->SetID(static_cast<uint32_t>(item->mId));
    item->mWindow = containerWin;
    InsertChild(As<ifaces::cIGZWin>(containerWin));

    cRZAutoRefCount<cPieMenuItemWinProc> proc(new cPieMenuItemWinProc());
    container->SetWinProc(proc.Get());

    cRZAutoRefCount<cIGZWinText> text;
    GZCOM()->GetClassObject(0x592u, cIGZWinText::kIID, text.AsPPVoid());
    text->SetStyle(cIGZWinText::kStyleNotify, true);
    text->SetTextColor(IsDisabledItemId(item->mId) ? mTextColorDisabled : mTextColorNormal);
    text->GetWindow()->SetCaption(&item->mLabel);
    text->GetWindow()->SetID(kItemTextChildId);
    text->SetFont(mFont.Get());
    text->SizeToText(true, false);
    containerWin->InsertChild(As<ifaces::cIGZWin>(text->GetWindow()));
    text->SetFill(false);

    std::vector<uint32_t> iconIds;
    if (item->mInteraction) {
        if (item->mInteraction->GetTypeSubQueue() != 0) {
            iconIds.push_back(kSubQueueIconId);
        }
        uint16_t mask = item->mIconMask;
        if (mask != 0) {
            cRZString key;
            for (uint32_t bit = 0; bit < 16 && mask != 0; ++bit) {
                const auto bitMask = static_cast<uint16_t>(1u << bit);
                if ((mask & bitMask) != 0) {
                    mask &= static_cast<uint16_t>(~bitMask);
                    key.Sprintf("kIcon%d", bit);
                    if (const uint32_t iconId = GetPropUint(mProps, key.ToChar(), true)) {
                        iconIds.push_back(iconId);
                    }
                }
            }
        }
    }

    uint32_t leftSuffix = 0;
    uint32_t rightSuffix = 0;
    uint32_t centerTailSuffix = 0;
    uint32_t hlSuffix = 0;
    int32_t alignMode = 0;
    bool hasCenterTail = false;
    switch (item->mPlacement) {
    case 0:
        leftSuffix = 0x100u;
        rightSuffix = 0x200u;
        hlSuffix = 0x10000u;
        alignMode = 2;
        break;
    case 1:
        leftSuffix = 0x100u;
        rightSuffix = 0x200u;
        centerTailSuffix = 1u;
        hlSuffix = 0x100001u;
        alignMode = 2;
        hasCenterTail = true;
        break;
    case 2:
        leftSuffix = 0x10u;
        rightSuffix = 0x200u;
        hlSuffix = 0x100010u;
        alignMode = 0;
        break;
    case 3:
        leftSuffix = 0x08u;
        rightSuffix = 0x200u;
        hlSuffix = 0x100008u;
        alignMode = 0;
        break;
    case 4:
        leftSuffix = 0x40u;
        rightSuffix = 0x200u;
        hlSuffix = 0x100040u;
        alignMode = 0;
        break;
    case 5:
        leftSuffix = 0x100u;
        rightSuffix = 0x200u;
        centerTailSuffix = 2u;
        hlSuffix = 0x100002u;
        alignMode = 2;
        hasCenterTail = true;
        break;
    case 6:
        leftSuffix = 0x100u;
        rightSuffix = 0x80u;
        hlSuffix = 0x100080u;
        alignMode = 1;
        break;
    case 7:
        leftSuffix = 0x100u;
        rightSuffix = 0x04u;
        hlSuffix = 0x100004u;
        alignMode = 1;
        break;
    case 8:
        leftSuffix = 0x100u;
        rightSuffix = 0x20u;
        hlSuffix = 0x100020u;
        alignMode = 1;
        break;
    default:
        break;
    }

    cRZAutoRefCount<cIGZWinBitmap> leftCap;
    cRZAutoRefCount<cIGZWinBitmap> midLeft;
    cRZAutoRefCount<cIGZWinBitmap> rightCap;
    cRZAutoRefCount<cIGZWinBitmap> centerTail;
    cRZAutoRefCount<cIGZWinBitmap> midRight;
    cRZAutoRefCount<cIGZWinBitmap> hlCap;
    cRZAutoRefCount<cIGZWinFlatRect> iconContainer;

    GZCOM()->GetClassObject(cIGZWinFlatRect::kClassID, cIGZWinFlatRect::kIID, iconContainer.AsPPVoid());
    iconContainer->GetWindow()->SetFlag(0x10000u, 0u);
    iconContainer->SetStyle(cIGZWinFlatRect::kNoFill);
    iconContainer->GetWindow()->SetSize(0, 0);

    const bool disabled = IsDisabledItemId(item->mId);
    const uint32_t prefix = disabled ? kPrefixDisabled : item->mImagePrefix;
    const uint32_t effectiveHlSuffix = disabled ? (hlSuffix & ~0x100000u) : hlSuffix;

    SetItemPartImage(prefix | leftSuffix, leftCap.AsOut());
    SetItemPartImage(prefix | 0x10000u, midLeft.AsOut());
    SetItemPartImage(prefix | rightSuffix, rightCap.AsOut());
    SetItemPartImage(prefix | effectiveHlSuffix, hlCap.AsOut());

    for (uint32_t iconId : iconIds) {
        cRZAutoRefCount<cIGZWinBitmap> iconBmp;
        SetItemPartImage(iconId, iconBmp.AsOut());
        if (iconBmp) {
            auto *const iconWin = static_cast<cIGZWin *>(iconBmp->GetWindow());
            iconContainer->GetWindow()->InsertChild(As<ifaces::cIGZWin>(iconWin));
            const int32_t curW = iconContainer->GetWindow()->GetWidth();
            iconWin->MoveTo(curW, 0);
            const int32_t iconH = iconWin->GetHeight();
            const int32_t iconW = iconWin->GetWidth();
            iconContainer->GetWindow()->SetSize(curW + iconW, iconH);
        }
    }

    int32_t midWidth = text->GetWindow()->GetWidth();
    const int32_t midHeight = static_cast<cIGZWin *>(midLeft->GetWindow())->GetHeight();
    int32_t capY = 0;

    if (!iconIds.empty()) {
        cIGZWinBitmap *const capRef = (alignMode == 0) ? rightCap.Get() : leftCap.Get();
        const int32_t capW = static_cast<cIGZWin *>(capRef->GetWindow())->GetWidth();
        const int32_t iconsW = iconContainer->GetWindow()->GetWidth();
        midWidth = midWidth - capW + iconsW;
    }

    if (hasCenterTail) {
        SetItemPartImage(prefix | centerTailSuffix, centerTail.AsOut());
        SetItemPartImage(prefix | 0x10000u, midRight.AsOut());
        const int32_t tailW = static_cast<cIGZWin *>(centerTail->GetWindow())->GetWidth();
        midWidth = (midWidth - tailW) / 2;
        if (item->mPlacement == 5) {
            capY = static_cast<cIGZWin *>(centerTail->GetWindow())->GetHeight() - midHeight;
        }
    }

    const int32_t stretchW = midWidth > 0 ? midWidth : 0;

    auto *const leftCapWin = static_cast<cIGZWin *>(leftCap->GetWindow());
    containerWin->InsertChild(As<ifaces::cIGZWin>(leftCapWin));
    leftCapWin->MoveTo(0, capY);
    const int32_t *const leftArea = leftCapWin->GetAreaPtr();
    cGZRect unionBounds{leftArea[0], leftArea[1], leftArea[2], leftArea[3]};
    if (alignMode == 0) {
        leftCapWin->SetID(2);
        static_cast<cIGZWin *>(hlCap->GetWindow())->MoveTo(0, capY);
    }

    int32_t curX = leftCapWin->GetWidth();
    int32_t totalWidth = leftCapWin->GetWidth();

    auto *const midLeftWin = static_cast<cIGZWin *>(midLeft->GetWindow());
    midLeftWin->SetSize(stretchW, midHeight);
    if (stretchW > 3) midLeft->SetFlag(cIGZWinBitmap::kFlagEdgeImage, true);
    midLeftWin->MoveTo(curX, capY);
    containerWin->InsertChild(As<ifaces::cIGZWin>(midLeftWin));
    UnionRectInto(unionBounds, unionBounds, midLeftWin->GetAreaPtr());
    curX += midLeftWin->GetWidth();
    totalWidth += midLeftWin->GetWidth();

    if (hasCenterTail) {
        auto *const tailWin = static_cast<cIGZWin *>(centerTail->GetWindow());
        tailWin->MoveTo(curX, 0);
        containerWin->InsertChild(As<ifaces::cIGZWin>(tailWin));
        UnionRectInto(unionBounds, unionBounds, tailWin->GetAreaPtr());
        static_cast<cIGZWin *>(hlCap->GetWindow())->MoveTo(curX, 0);
        tailWin->SetID(2);
        curX += tailWin->GetWidth();
        totalWidth += tailWin->GetWidth();

        auto *const midRightWin = static_cast<cIGZWin *>(midRight->GetWindow());
        midRightWin->SetSize(stretchW, midHeight);
        if (stretchW > 3) midRight->SetFlag(cIGZWinBitmap::kFlagEdgeImage, true);
        midRightWin->MoveTo(curX, capY);
        containerWin->InsertChild(As<ifaces::cIGZWin>(midRightWin));
        UnionRectInto(unionBounds, unionBounds, midRightWin->GetAreaPtr());
        curX += midRightWin->GetWidth();
        totalWidth += midRightWin->GetWidth();
    }

    auto *const rightCapWin = static_cast<cIGZWin *>(rightCap->GetWindow());
    rightCapWin->MoveTo(curX, capY);
    containerWin->InsertChild(As<ifaces::cIGZWin>(rightCapWin));
    UnionRectInto(unionBounds, unionBounds, rightCapWin->GetAreaPtr());
    if (alignMode == 1) {
        static_cast<cIGZWin *>(hlCap->GetWindow())->MoveTo(curX, capY);
        rightCapWin->SetID(2);
    }
    totalWidth += rightCapWin->GetWidth();

    auto *const hlWin = static_cast<cIGZWin *>(hlCap->GetWindow());
    hlWin->SetFlag(1u, 0u);
    hlWin->SetID(1);
    containerWin->InsertChild(As<ifaces::cIGZWin>(hlWin));

    containerWin->SetAreaRect(&unionBounds.left);
    containerWin->BringChildToFront(As<ifaces::cIGZWin>(text->GetWindow()));

    int32_t textX = leftCapWin->GetRight();
    if (alignMode == 2) {
        textX = (totalWidth - text->GetWindow()->GetWidth()) / 2;
    }
    if (!iconIds.empty()) {
        containerWin->InsertChild(As<ifaces::cIGZWin>(iconContainer->GetWindow()));
        if (alignMode == 1) {
            iconContainer->GetWindow()->MoveTo(leftCapWin->GetLeft(), capY);
            textX = iconContainer->GetWindow()->GetRight();
        } else {
            const int32_t iconsW = iconContainer->GetWindow()->GetWidth();
            const int32_t rightEdge = rightCapWin->GetRight();
            iconContainer->GetWindow()->MoveTo(rightEdge - iconsW, capY);
            textX = leftCapWin->GetRight();
        }
    }

    text->GetWindow()->SetFlag(0x800u, 0u);
    const int32_t textH = text->GetWindow()->GetHeight();
    const int32_t capH = leftCapWin->GetHeight();
    text->GetWindow()->MoveTo(textX, (capH - textH) / 2 + capY);
    return true;
}

// 0x5caaec
bool cTSWinPieMenu::LayoutItemWindow(PieMenuItem *item)
{
    cRZAutoRefCount<ifaces::cIGZWin> win(GetChildWindowFromID(static_cast<uint32_t>(item->mId)));
    int32_t x = item->mPosX;
    int32_t y = item->mPosY;
    switch (item->mPlacement) {
    case 0:
        x -= win->GetWidth() / 2;
        y -= win->GetHeight() / 2;
        break;
    case 1:
        x -= win->GetWidth() / 2;
        y -= kSectorOffsets[0].dy;
        break;
    case 2:
        x -= kSectorOffsets[1].dx;
        y -= kSectorOffsets[1].dy;
        break;
    case 3:
        x -= kSectorOffsets[2].dx;
        y -= kSectorOffsets[2].dy;
        break;
    case 4:
        x -= kSectorOffsets[3].dx;
        y -= kSectorOffsets[3].dy;
        break;
    case 5:
        x -= win->GetWidth() / 2;
        y -= kSectorOffsets[4].dy;
        break;
    case 6:
        x += kSectorOffsets[5].dx - win->GetWidth();
        y -= kSectorOffsets[5].dy;
        break;
    case 7:
        x += kSectorOffsets[6].dx - win->GetWidth();
        y -= kSectorOffsets[6].dy;
        break;
    case 8:
        x += kSectorOffsets[7].dx - win->GetWidth();
        y -= kSectorOffsets[7].dy;
        break;
    default:
        break;
    }
    item->mWindowX = x;
    item->mWindowY = y;
    win->MoveTo(x, y);
    win->SetVisible(1u);
    return true;
}

// 0x5c92e7
void cTSWinPieMenu::CreateCenterItemWindow(const cGZRect &bounds)
{
    if (mTitle.IsEmpty()) return;
    mCenterItem.mLabel.mString = mTitle.mString;
    PositionItem(&mCenterItem, mCenterX, mCenterY, 0, 0, 0.0f);
    CreateItemWindow(&mCenterItem);
    LayoutItemWindow(&mCenterItem);

    cRZAutoRefCount<cIGZWin> win(mCenterItem.mWindow);
    const int32_t left = win->GetLeft();
    const int32_t top = win->GetTop();
    win->MoveTo(left - bounds.left, top - bounds.top);
    win->SetFlag(0x800u, 1u);
    win->MoveNextTo(As<ifaces::cIGZWin>(mHeadWin.Get()), true);
    win->SetFlag(0x800u, 0u);
    mItemMap[mCenterItem.mId] = &mCenterItem;
}

// 0x5ca399
void cTSWinPieMenu::FitOnScreen(cGZRect *bounds)
{
    const int32_t *const mainRect = GetMainWindow()->GetScreenAreaPtr();
    const int32_t minLeft = mainRect[0] + mMarginX;
    const int32_t minTop = mainRect[1] + mMarginY;
    const int32_t maxRight = mainRect[2] - mMarginX;
    const int32_t maxBottom = mainRect[3] - mMarginY;

    int32_t dx = 0;
    int32_t dy = 0;
    if (bounds->left < minLeft) {
        dx = minLeft - bounds->left;
    } else if (bounds->right > maxRight) {
        dx = maxRight - bounds->right;
    }
    if (bounds->top < minTop) {
        dy = minTop - bounds->top;
    } else if (bounds->bottom > maxBottom) {
        dy = maxBottom - bounds->bottom;
    }

    if (mWinMgr) mWinMgr->ScaleUp(&dx, &dy);

    bounds->left += dx;
    bounds->top += dy;
    bounds->right += dx;
    bounds->bottom += dy;
    SetArea(bounds->left, bounds->top, bounds->right, bounds->bottom);

    mOrigCenterX = mCenterX;
    mOrigCenterY = mCenterY;
    mCenterX += dx;
    mCenterY += dy;
}

// 0x5ca658
bool cTSWinPieMenu::LayoutItems(std::list<PieMenuItem> *items)
{
    const auto itemCount = static_cast<int32_t>(items->size());
    cIGZWin *const headWin = GetHeadWindow();
    headWin->SetVisible(1u);
    const int32_t headH = headWin->GetHeight();
    const int32_t headW = headWin->GetWidth();
    headWin->MoveTo(mHeadCenterX - headW / 2, mHeadCenterY - headH / 2);

    const int32_t *const headArea = headWin->GetAreaPtr();
    cGZRect unionBounds{headArea[0], headArea[1], headArea[2], headArea[3]};
    // DEVIATION(dead): 0x5ca658 calls headWin->GetScreenAreaPtr() and looks up "kHeadAreaInflateForItemOverlap" without
    // using either result; omitted.
    const float angleStep = ComputeAngleStep(itemCount);

    struct UsedPoint {
        int32_t x;
        int32_t y;
    };
    std::list<UsedPoint> usedPoints;
    auto isUsed = [&](int32_t px, int32_t py) {
        for (const UsedPoint &pt : usedPoints) {
            if (pt.x == px && pt.y == py) return true;
        }
        return false;
    };

    float angle = 0.0f;
    for (PieMenuItem &item : *items) {
        auto normalizeAngle = [&](float a) {
            if (a > kTwoPi) a -= kTwoPi;
            if (a > 0.0f && a != angleStep && a < angleStep + angleStep &&
                std::fabs(a - angleStep) < angleStep * 0.5f) {
                a = angleStep;
            }
            return a;
        };

        angle = normalizeAngle(angle);
        int32_t dx = static_cast<int32_t>(static_cast<float>(std::sin(static_cast<double>(angle))) *
                                          static_cast<float>(mItemRadius));
        int32_t dy = static_cast<int32_t>(static_cast<float>(std::cos(static_cast<double>(angle))) *
                                          static_cast<float>(mItemRadius));
        int32_t px = mCenterX + dx;
        int32_t py = mCenterY - dy;

        while (isUsed(px, py)) {
            angle = normalizeAngle(angle + angleStep);
            dx = static_cast<int32_t>(static_cast<float>(std::sin(static_cast<double>(angle))) *
                                      static_cast<float>(mItemRadius));
            dy = static_cast<int32_t>(static_cast<float>(std::cos(static_cast<double>(angle))) *
                                      static_cast<float>(mItemRadius));
            px = mCenterX + dx;
            py = mCenterY - dy;
        }
        usedPoints.push_back({px, py});

        PositionItem(&item, px, py, dx, dy, angle);
        CreateItemWindow(&item);
        LayoutItemWindow(&item);

        cRZAutoRefCount<cIGZWin> itemWin(item.mWindow);
        UnionRectInto(unionBounds, unionBounds, itemWin->GetAreaPtr());
        mItemMap[item.mId] = &item;

        angle += angleStep;
    }

    if (mHeadWin) {
        mHeadWin->SetFlag(0x800u, 1u);
        mHeadWin->MoveToEnd();
        mHeadWin->SetFlag(0x800u, 0u);
    }

    CreateCenterItemWindow(unionBounds);

    for (PieMenuItem &item : *items) {
        cRZAutoRefCount<cIGZWin> itemWin(item.mWindow);
        const int32_t left = itemWin->GetLeft();
        const int32_t top = itemWin->GetTop();
        itemWin->MoveTo(left - unionBounds.left, top - unionBounds.top);
    }

    const int32_t headTop = headWin->GetTop();
    const int32_t headLeft = headWin->GetLeft();
    headWin->MoveTo(headLeft - unionBounds.left, headTop - unionBounds.top);

    FitOnScreen(&unionBounds);
    return true;
}

// 0x5c8434
bool cTSWinPieMenu::Activate()
{
    if (IsActivated()) return true;
    cGZWin::Activate();
    SetFlag(0x2000u, 1u);

    ScopedRef scriptSvcRef{nullptr};
    AcquireUIScriptService(&scriptSvcRef);
    struct ScriptSvcGuard {
        ScopedRef &ref;
        ~ScriptSvcGuard() { ref.ReleaseObject(); }
    } scriptSvcGuard{scriptSvcRef};
    auto *const scriptSvc = static_cast<cIGZUIScriptService *>(scriptSvcRef.mObject);

    cRZAutoRefCount<cIGZUILegacyScriptService> legacySvc;
    scriptSvc->QueryInterface(cIGZUILegacyScriptService::kIID, legacySvc.AsPPVoid());
    legacySvc->PushNewScript(static_cast<cGZWin *>(this));

    cGZUIScriptKey scriptKey{0u, 0xa99d8a11u, 0x090617b7u, 0u};
    auto *const compiled = static_cast<cIGZScriptableControlSet *>(scriptSvc->CompileNode(&scriptKey));
    mScriptSet.Assign(compiled);
    if (!mScriptSet) {
        return false;
    }
    compiled->Release();

    LoadPropsFromChild(mProps, this, kPropBagChildId);

    mFontId = kDefaultFontId;
    if (HasProp(mProps, "kPieMenuFont")) {
        mFontId = GetPropUint(mProps, "kPieMenuFont", true);
    }
    auto *const ctrlMgr = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB());
    mFont.Assign(static_cast<cIGZFont *>(ctrlMgr->GetFont(mFontId)));
    if (!mFont) {
        mFont.Assign(static_cast<cIGZFont *>(
            static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB())->GetFont(kDefaultFontId)));
    }

    uint32_t parsedColor = 0xff000000u;
    mTextColorNormal = PieMenuDefaultNormalColor();
    if (GetPropColor(mProps, "kPieMenuTextColorNormal", &parsedColor)) mTextColorNormal = parsedColor;

    mTextColorDisabled = PieMenuDefaultDisabledColor();
    if (GetPropColor(mProps, "kPieMenuTextColorDisabled", &parsedColor)) mTextColorDisabled = parsedColor;

    mTextColorHighlighted = PieMenuDefaultHighlightedColor();
    if (GetPropColor(mProps, "kPieMenuTextColorHighlited", &parsedColor)) mTextColorHighlighted = parsedColor;

    if (!mOverflowItems.empty() && !mItems.empty()) {
        if (mItems.front().mId != kItemMore) {
            PieMenuItem evicted = mItems.back();
            mItems.pop_back();
            if (evicted.mChildren.empty()) {
                evicted.mLabel.mString = evicted.mFullPath.mString;
                evicted.mRemainingPath.mString = evicted.mFullPath.mString;
                mOverflowItems.push_front(evicted);
            } else {
                std::list<PieMenuItem> leaves;
                CollectLeafItems(evicted, leaves);
                for (auto it = leaves.rbegin(); it != leaves.rend(); ++it) {
                    it->mLabel.mString = it->mFullPath.mString;
                    it->mRemainingPath.mString = it->mFullPath.mString;
                    mOverflowItems.push_front(*it);
                }
            }

            PieMenuItem moreItem;
            const cRZString moreLabel = LoadMoreLabel();
            moreItem.mLabel.mString = moreLabel.mString;
            moreItem.mRemainingPath.mString = moreLabel.mString;
            moreItem.mId = kItemMore;
            moreItem.mImagePrefix = mTitle.IsEmpty() ? kPrefixPrimary : kPrefixSecondary;
            moreItem.mEmoteType = 3;
            moreItem.mInteraction = nullptr;
            mItems.push_front(moreItem);
        }
    }

    LayoutItems(&mItems);
    SetPerson(mPerson.Get());

    auto *const winMgr = GetWinMgr();
    int32_t curX = mCenterX;
    int32_t curY = mCenterY;
    winMgr->ScaleUp(&curX, &curY);
    winMgr->SetCursorPos(curX, curY);

    if (const int32_t radius = GetPropInt(mProps, "kItemRadius")) mItemRadius = radius;
    if (const int32_t cancel = GetPropInt(mProps, "kCancelBoundary")) mCancelBoundary = cancel;
    if (const int32_t gesture = GetPropInt(mProps, "kGesturePickBoundary")) mGesturePickBoundary = gesture;

    return true;
}

// 0x5cae56
int32_t cTSWinPieMenu::CreateSubMenu(int32_t targetObjectId, std::list<PieMenuItem> items, int32_t x, int32_t y,
                                     int32_t *outSelectedId, const PieMenuItem *centerItem, bool isMoreSubMenu)
{
    if (items.empty()) return static_cast<int32_t>(kModalCancel);
    const int32_t firstId = items.front().mId;
    if (firstId == kItemMore && items.size() == 1) return static_cast<int32_t>(kModalMoreWrap);

    Hide();
    cRZAutoRefCount<cITSWinPieMenu> subMenu;
    GZCOM()->GetClassObject(kClassId, cITSWinPieMenu::kIID, subMenu.AsPPVoid());

    cRZAutoRefCount<cIGZWin> subWin;
    subMenu->QueryInterface(cIGZWin::kIid, subWin.AsPPVoid());

    subMenu->SetIsMoreSubMenu(isMoreSubMenu);
    subMenu->SetNestDepth(isMoreSubMenu ? mNestDepth : mNestDepth + 1);
    subMenu->SetHeadSize(mHeadWidth, mHeadHeight);
    subMenu->SetPerson(mPerson.Get());
    subMenu->SetAnimateHead(mAnimateHead);

    if (centerItem) {
        const int32_t *const headRect = GetHeadWindow()->GetScreenAreaPtr();
        subMenu->SetHeadCenter((headRect[2] + headRect[0]) / 2, (headRect[3] + headRect[1]) / 2);
        subMenu->SetCenterItem(&centerItem->mLabel, centerItem->mImagePrefix, centerItem->mInteraction,
                               centerItem->mIconMask);
    }

    for (const PieMenuItem &entry : items) {
        uint32_t prefix = entry.mImagePrefix;
        if (centerItem && prefix == kPrefixPrimary) prefix = kPrefixSecondary;
        subMenu->AddItem(entry.mId, &entry.mRemainingPath, prefix, entry.mInteraction);
    }

    cRZAutoRefCount<cIGZWin> subWinMsg;
    if (firstId == kItemMore) {
        if (subMenu->QueryInterface(cIGZWin::kIid, subWinMsg.AsPPVoid())) {
            int32_t cx = x;
            int32_t cy = y;
            auto *const winMgr = GetWinMgr();
            winMgr->GetCursorPos(&cx, &cy);
            winMgr->PostWinMessage(subWinMsg.Get(), 3u, kModalMore, static_cast<uint32_t>(cx),
                                   static_cast<uint32_t>(cy));
        }
    }

    return subMenu->DoModal(targetObjectId, x, y, outSelectedId);
}

// 0x5c7ccf
int32_t cTSWinPieMenu::DoModal(int32_t targetObjectId, int32_t x, int32_t y, int32_t *outSelectedId)
{
    SetProperty(kModalPropId, As<ifaces::cIGZVariant>(new cRZVariant(true)));
    mTargetObjectId = static_cast<int16_t>(targetObjectId);

    int32_t modalResult = static_cast<int32_t>(kModalCancel);
    auto *const winMgr = GetWinMgr();
    if (winMgr) {
        SetCenter(x, y);
        if (mHeadCenterX == 0 && mHeadCenterY == 0) {
            SetHeadCenter(x, y);
        }
        if (!mIsMoreSubMenu && mTitle.IsEmpty()) {
            PlayPieMenuSound(PieMenuPrimarySoundKey());
        }

        bool keepLooping = false;
        do {
            keepLooping = false;
            SetVisible(1u);
            modalResult = static_cast<int32_t>(winMgr->DoModal(static_cast<cGZWin *>(this)));
            if (modalResult == static_cast<int32_t>(kModalSelect)) {
                PieMenuItem *const chosen = mItemMap[mSelectedItemId];
                if (chosen->mChildren.empty()) {
                    *outSelectedId = mSelectedItemId;
                    break;
                }
                cRZAutoRefCount<cIGZWin> itemWin(chosen->mWindow);
                cRZAutoRefCount<ifaces::cIGZWin> textWin(itemWin->GetChildWindowFromID(kItemTextChildId));
                const int32_t *const rect = itemWin->GetScreenAreaPtr();
                const int32_t subX = (rect[2] + rect[0]) / 2;
                const int32_t subY = (rect[3] + rect[1]) / 2;
                modalResult =
                    CreateSubMenu(targetObjectId, chosen->mChildren, subX, subY, outSelectedId, chosen, false);
                keepLooping = (modalResult == static_cast<int32_t>(kModalBack));
                itemWin->BringChildToFront(textWin.Get());
            } else if (modalResult == static_cast<int32_t>(kModalMore)) {
                if (!mIsMoreSubMenu && mOverflowItems.empty()) break;

                std::list<PieMenuItem> moreList = mOverflowItems;
                PieMenuItem moreEntry;
                const cRZString moreLabel = LoadMoreLabel();
                moreEntry.mLabel.mString = moreLabel.mString;
                moreEntry.mRemainingPath.mString = moreLabel.mString;
                moreEntry.mId = kItemMore;
                moreEntry.mEmoteType = 3;
                moreEntry.mInteraction = nullptr;
                moreEntry.mImagePrefix = mTitle.IsEmpty() ? kPrefixPrimary : kPrefixSecondary;
                moreList.push_front(moreEntry);

                const PieMenuItem *const centerPtr = mTitle.IsEmpty() ? nullptr : &mCenterItem;
                modalResult = CreateSubMenu(targetObjectId, moreList, x, y, outSelectedId, centerPtr, true);
                keepLooping = (!mIsMoreSubMenu && modalResult == static_cast<int32_t>(kModalMoreWrap));
            } else {
                if (modalResult != static_cast<int32_t>(kModalBack)) {
                    modalResult = static_cast<int32_t>(kModalCancel);
                }
                break;
            }
        } while (keepLooping);
    }

    Teardown();
    return modalResult;
}
