#include "gz/cGZAny.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZPropertySet.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/ObjectTracker.h"
#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSInventoryToken.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSUIThumbnailService.h"
#include "ifaces/cITSWantSimulator.h"
#include "ifaces/cTSBehavior.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeStackElem.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "sg/EffectKeys.h" // EffectManagerOf
#include "sg/cTextureManager.h"
#include "simantics/PrimAACommon.h"
#include "ts/cITSEffectsExtension.h"
#include "ts/cITSSlot.h"
#include "ts/cITSVisualEffectFull.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSWantInstance.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"

#include <cstddef>
#include <cstdint>
#include <vector>

using namespace primAA;

// SimAntics opcode 0x70, Effect (0x5805c0). The handler picks a target object (operand 1: scope byte +5, id word +6;
// error 0x17), the object's scene component (FindModelInterface with 0xfa1c39f7 / 0xfa1c39ed; error 0x50), loads the
// effect name from string table 0x8f (param word +8, or this's data word 0 with flag bit 3; entry + 1, for the
// locale's group chosen by flag bits 0 and 1), finds the effect manager of the component's owner (EffectManagerOf) and
// acts by the mode in param byte +4:
//   0, 0xf, 1, 6   add an effect (Dispatch: kinds 0, 2, 4 with the name and the group text) or, with flag bit 7,
//                  a counted one (CreateEffect, then the target's QueueTimedEffect); 0xf marks the "looping" flag
//   2, 3           add an effect of kind 1 / 3
//   4, 5, 14       StopByKind with (0,2)+(0,5) / (1,7) / (0,0)
//   7              ask the manager for the discriminators of the name (CollectDiscriminators) and append them
//   8, 9           StopByKind (1,2) + target ClearEffectQueue / RemoveByKind
//   10..13         SendEvent with 0xf and the mode - 10 as a float
// Modes 0 and 1 then fetch the effect object back (FindEffect) and attach what the flags name (bits 12, 2, 5, 4,
// 13 and the final record, bit 11/9), ending with SetResource (3, target).

namespace {

#pragma pack(push, 1)
struct Prim70Param {
    uint32_t mHeader;      // +0x00
    uint8_t mMode;         // +0x04
    uint8_t mTargetScope;  // +0x05
    uint16_t mTargetId;    // +0x06
    int16_t mNameIndex;    // +0x08
    uint8_t mSlotIndex;    // +0x0a
    uint8_t mReserved[2];  // +0x0b..+0x0c
    uint8_t mSlotKind;     // +0x0d
    uint16_t mFlags;       // +0x0e
    uint8_t mAttachScope;  // +0x10
    uint16_t mAttachId;    // +0x11
    uint8_t mTextEntry;    // +0x13

    bool Flag(int bit) const { return ((mFlags >> bit) & 1u) != 0u; }
};
#pragma pack(pop)
static_assert(offsetof(Prim70Param, mMode) == 0x04, "Prim70Param layout");
static_assert(offsetof(Prim70Param, mTargetScope) == 0x05, "Prim70Param layout");
static_assert(offsetof(Prim70Param, mTargetId) == 0x06, "Prim70Param layout");
static_assert(offsetof(Prim70Param, mNameIndex) == 0x08, "Prim70Param layout");
static_assert(offsetof(Prim70Param, mSlotIndex) == 0x0a, "Prim70Param layout");
static_assert(offsetof(Prim70Param, mSlotKind) == 0x0d, "Prim70Param layout");
static_assert(offsetof(Prim70Param, mFlags) == 0x0e, "Prim70Param layout");
static_assert(offsetof(Prim70Param, mAttachScope) == 0x10, "Prim70Param layout");
static_assert(offsetof(Prim70Param, mAttachId) == 0x11, "Prim70Param layout");
static_assert(offsetof(Prim70Param, mTextEntry) == 0x13, "Prim70Param layout");

constexpr uint32_t kEffectNameTable = 0x8f;
constexpr uint32_t kEffectTextTable = 0x95;
constexpr uint32_t kObjectTrackerIid = 0x5a6216f6u;
constexpr uint32_t kPersonIid = 0x5a69d3d5u;
constexpr uint32_t kHeadlineServiceId = 0x0ac1887eu;
constexpr uint32_t kPropertySetStringIid = 0x4bb0d269u;
constexpr uint32_t kThumbnailOptionField = 0xccu;

constexpr const char kFormatBalloon[] = "BalloonEffectThumbnail_WantFear_0x%08x";
constexpr const char kFormatBalloonKey[] = "BalloonEffectThumbnail_WantFear_0x%08x_0x%08x";
constexpr const char kFormatPair[] = "_0x%08x_0x%08x";
constexpr const char kHeadlinesName[] = "ShowHeadlines";

// The want/fear pointer vector returned by cITSWantSimulator::GetWantList / GetFearList.
struct WantInstanceVec {
    cITSWantInstance **mFirst;
    cITSWantInstance **mLast;
    cITSWantInstance **mEnd;

    uint32_t Size() const { return static_cast<uint32_t>(mLast - mFirst); }
};
static_assert(sizeof(WantInstanceVec) == 12, "WantInstanceVec layout");

// A 32-bit texture handle: takes a reference on it when built (AddRefId) and releases it (ReleaseId) unless -1.
struct TextureHandle {
    int32_t v;
    explicit TextureHandle(int32_t handle) : v(handle) { Service()->AddRefId(static_cast<uint32_t>(handle)); }
    TextureHandle(const TextureHandle &) = delete;
    TextureHandle &operator=(const TextureHandle &) = delete;
    ~TextureHandle() noexcept(false)
    {
        if (v != -1) {
            Service()->ReleaseId(static_cast<uint32_t>(v));
            v = -1;
        }
    }
    bool Invalid() const { return v == -1; }
    static nGZSceneGraph::cITextureManager *Service() { return nGZSceneGraph::TextureManager(); }
};

inline cITSUIPaintingService *PaintingService() // 0x20e006
{
    return GetCachedPaintingService();
}

inline cITSUIServiceManager *UIServiceManager()
{
    return static_cast<cITSUIServiceManager *>(GetUIServiceManager());
}

// The reference 0x1cbaf3 fills from the framework service (0x0ac1887e / 0x4bb0d269); released on scope exit.
struct HeadlineSettings {
    cIGZPropertySetString *p = nullptr;
    HeadlineSettings()
    {
        if (cIGZFrameWork *service = RZFramework()) {
            void *raw = nullptr;
            service->GetSystemService(kHeadlineServiceId, kPropertySetStringIid, &raw);
            p = static_cast<cIGZPropertySetString *>(raw);
        }
    }
    HeadlineSettings(const HeadlineSettings &) = delete;
    HeadlineSettings &operator=(const HeadlineSettings &) = delete;
    ~HeadlineSettings() noexcept(false)
    {
        if (p) p->Release();
    }
};

} // namespace

uint32_t PrimAAObject::Prim70(void *frame, const PrimParamView *param)
{
    const auto *p = reinterpret_cast<const Prim70Param *>(param);
    auto *selfObj = As<ifaces::cTSObject>(this);
    auto *globals = As<ifaces::cITSGlobals>(mContext);
    auto *stackFrame = As<ifaces::cTSTreeStackElem>(frame);

    Text nameA; // the effect name
    const int16_t objectId = Read(this, p->mTargetScope, p->mTargetId);
    ifaces::GscObjectTable *byId = globals->GetObjectTable();
    void *target = byId->FindObject(static_cast<int32_t>(objectId));
    if (!target) Raise(0x17);
    auto *targetObj = As<ifaces::cTSObject>(target);

    const uint32_t mode = p->mMode;
    const uint32_t kind = p->mSlotKind;
    const uint32_t slotIndex = p->mSlotIndex;
    ifaces::cITSNeighborManager *settings = globals->GetNeighborManager();
    ifaces::GscObjectDefTable *lists = globals->GetObjectDefTable();
    auto *frameOwner = As<ifaces::cTSBehavior>(stackFrame->GetOwner());
    const uint32_t language = frameOwner->GetOwner();
    auto *entryOwner = static_cast<cITSObjectSelector *>(lists->FindRecord(language));

    int32_t nameIndex = p->mNameIndex;
    if (p->Flag(3)) nameIndex = DataWord(this, 0);
    if (nameIndex != -1 && (mode < 10 || mode > 13)) {
        nameIndex += 1;
        const uint32_t entry = static_cast<uint16_t>(nameIndex);
        if (p->Flag(0)) {
            LoadInto(nameA, kEffectNameTable, entry, kDefaultGroup);
        } else if (p->Flag(1)) {
            if (entryOwner->GetFileRef() != nullptr) {
                cITSObjectFileRef *group = entryOwner->GetFileRef();
                LoadInto(nameA, kEffectNameTable, entry, group->GetGroup());
            }
        } else {
            auto *group = As<ifaces::cTSBehavior>(entryOwner->GetBehavior());
            LoadInto(nameA, kEffectNameTable, entry, group->GetPrivateGroup());
        }
        if (nameA.str().empty()) Raise(0x4f);
    }

    // The scene component of the target (or, for a target that wraps another object, of the object behind it).
    VBRef component;
    component.r.ResetVirtualBase();
    targetObj->FindModelInterface(kIidA, kIidB, component.out());
    ifaces::cTSObject *base = targetObj;
    if (targetObj->ForwardsPrimitives() != 0) {
        OutRef iface; // released when the block ends, also when an error leaves it
        targetObj->QueryInterface(kObjectTrackerIid, &iface.p);
        // The query's answer is not checked (a missing interface faults here in the original).
        base = As<ifaces::ObjectTracker>(iface.p)->GetHost()->GetMainObject();
        component.r.ResetVirtualBase();
        base->FindModelInterface(kIidA, kIidB, component.out());
    }
    if (component.get() == nullptr) Raise(0x50);

    Text nameB; // the group text the manager calls fill in
    // The original also builds a 5-character default string ("Edith") here and never reads it: omitted.
    const bool plainModes = mode == 0 || mode == 1 || mode == 2 || mode == 3 || mode == 6 || mode == 7 || mode == 15;

    VBRef component2;
    if (base != nullptr) {
        component2.r.ResetVirtualBase();
        const bool found = base->FindModelInterface(kIidA, kIidB, component2.out()) != 0;
        if (found && plainModes) {
            cITSSlot *chosen = nullptr;
            switch (kind) {
            case 0:
                if (targetObj->GetModelSlot(slotIndex) != nullptr) {
                    auto *entryObject = static_cast<cITSRoutingSlot *>(targetObj->GetModelSlot(slotIndex));
                    chosen = entryObject->AsSlot();
                    targetObj->GetSlotName(chosen, 0u, &nameB.mText, 1u);
                }
                break;
            case 1:
                if (targetObj->GetRoutingSlot(slotIndex) != nullptr) {
                    auto *entryObject = static_cast<cITSRoutingSlot *>(targetObj->GetRoutingSlot(slotIndex));
                    chosen = entryObject->AsSlot();
                    targetObj->GetSlotName(chosen, 0u, &nameB.mText, 1u);
                }
                break;
            case 2:
                if (targetObj->GetSlot(static_cast<int32_t>(slotIndex)) != nullptr) {
                    auto *entryObject = static_cast<cITSRoutingSlot *>(targetObj->GetSlot(static_cast<int32_t>(slotIndex)));
                    chosen = entryObject->AsSlot();
                    targetObj->GetSlotName(chosen, 0u, &nameB.mText, 1u);
                }
                break;
            default:
                break;
            }
            if (chosen == nullptr) Raise(0x1b);
        }
    }

    // Headlines: the "ShowHeadlines" setting can switch the whole primitive off.
    if (base != nullptr && base->ObjectKind() == 2) {
        if (kind == 2 && slotIndex == 4) {
            gz::AnyBoolean holder(1);
            HeadlineSettings headlines;
            if (headlines.p != nullptr) {
                bool answered;
                {
                    GZServiceString name(kHeadlinesName);
                    answered = headlines.p->GetPropertyValue(&name, &holder);
                }
                if (answered && holder.mValue == 0) return 1;
            }
        }
    }

    int16_t groupWord = 0;
    if (p->Flag(6)) groupWord = DataWord(this, 1);
    if (nameIndex == -1 && mode != 5 && mode != 9 && mode != 8 && mode != 4 && mode != 14) Raise(0x83);
    if ((mode == 0 || mode == 1 || mode == 6) && targetObj->IsAvailable() == 0) return 1;

    // ORIGINAL-BUG: when the base object has no scene component (its slot 9 answers no) the getter gets a null
    // component and faults (the original does the same).
    nGZSceneGraph::cITSEffectsExtension *effects =
        nTSSG::EffectManagerOf(static_cast<nGZSceneGraph::cICompositionTreeNode *>(component2.get()));
    void *counted = nullptr;
    bool looping = false;
    const bool countedForm = p->Flag(7);

    // The counted form of modes 0, 1 and 6: CreateEffect, then the target's QueueTimedEffect with two data words.
    auto addCounted = [&](uint8_t flag) {
        counted = effects->CreateEffect(5u, nameA.c_str(), nameB.c_str(), static_cast<uint32_t>(static_cast<int32_t>(groupWord)), flag);
        const int32_t d3 = DataWord(this, 3);
        const int32_t d2 = DataWord(this, 2);
        targetObj->QueueTimedEffect(0u, counted, d2, d3, effects);
    };

    switch (mode) {
    case 9:
        effects->RemoveByKind(0u);
        break;
    case 8:
        effects->StopByKind(1u, 2);
        targetObj->ClearEffectQueue();
        break;
    case 15:
        looping = true;
        [[fallthrough]];
    case 0:
        if (countedForm) {
            addCounted(looping ? 1u : 0u);
        } else {
            effects->Dispatch(0u, nameA.c_str(), nameB.c_str(), 2u, static_cast<uint32_t>(static_cast<int32_t>(groupWord)),
                              looping ? 1u : 0u);
        }
        // Attribute 0x1d == -1 asks the effects extension to hide.
        if (static_cast<int16_t>(selfObj->GetAttribute(0x1du)) == -1) effects->SetHidden(1u);
        break;
    case 1:
        if (countedForm) {
            addCounted(0u);
        } else {
            effects->Dispatch(2u, nameA.c_str(), nameB.c_str(), 2u, static_cast<uint32_t>(static_cast<int32_t>(groupWord)), 0u);
        }
        break;
    case 2:
        effects->Dispatch(1u, nameA.c_str(), nameB.c_str(), 2u, 0u, 0u);
        break;
    case 3:
        effects->Dispatch(3u, nameA.c_str(), nameB.c_str(), 2u, 0u, 0u);
        break;
    case 4:
        effects->StopByKind(0u, 2);
        effects->StopByKind(0u, 5);
        break;
    case 14:
        effects->StopByKind(0u, 0);
        break;
    case 5:
        effects->StopByKind(1u, 7);
        break;
    case 6:
        if (countedForm) {
            addCounted(0u);
        } else {
            effects->Dispatch(4u, nameA.c_str(), nameB.c_str(), 2u, static_cast<uint32_t>(static_cast<int32_t>(groupWord)), 0u);
        }
        break;
    case 7: {
        if (static_cast<int16_t>(selfObj->GetCinematicTargetCount()) < 1) Raise(0x6c);
        auto *list = static_cast<ShortVec *>(selfObj->GetCinematicTarget(0));
        if (list != nullptr) {
            list->Clear();
            // Collect into std::vector<uint16_t> to match cITSEffectsExtension::CollectDiscriminators's
            // declared allocator and type (src/ts/cITSEffectsExtension.h; its first parameter is also
            // declared const uint16_t * even though SimAntics passes the narrow bone name string).
            std::vector<uint16_t> shorts;
            if (effects->CollectDiscriminators(reinterpret_cast<const uint16_t *>(nameB.c_str()), &shorts)) {
                for (uint16_t v : shorts) list->PushBack(static_cast<int16_t>(v));
            }
        }
        break;
    }
    case 10:
    case 11:
    case 12:
    case 13: {
        float amount = static_cast<float>(static_cast<int32_t>(mode) - 10);
        effects->SendEvent(0xfu, &amount, 1u);
        break;
    }
    default:
        break;
    }

    if (mode == 0 || mode == 1) {
        auto *effect = static_cast<nTSSG::cITSVisualEffectFull *>(
            effects->FindEffect(nameA.c_str(), nameB.c_str(), static_cast<uint32_t>(static_cast<int32_t>(groupWord))));
        if (effect != nullptr) {
            cITSObjectSelector *record = nullptr; // the object whose record the final text describes
            if (p->Flag(12)) {
                Text text;
                const uint32_t handle = PaintingService()->CreateNumberTexture(static_cast<int32_t>(DataWord(this, 6)), text.mText.AsInterface());
                TextureHandle tag(static_cast<int32_t>(handle));
                if (!tag.Invalid()) effect->SetResource(0u, NewStringCopy(text.mText)->AsInterface());
            } else if (p->Flag(2)) {
                if (p->Flag(8)) {
                    const uint32_t id = mInventoryCursor->GetGuid();
                    record = static_cast<cITSObjectSelector *>(lists->FindRecord(id));
                } else if (p->Flag(10)) {
                    const uint32_t low = static_cast<uint16_t>(DataWord(this, 4));
                    const int32_t high = DataWord(this, 5);
                    record = static_cast<cITSObjectSelector *>(lists->FindRecord(low | static_cast<uint32_t>(high << 16)));
                } else {
                    const int16_t id = Read(this, p->mAttachScope, p->mAttachId);
                    void *object = byId->FindObject(static_cast<int32_t>(id));
                    if (!object) Raise(0x17);
                    record = As<cITSObjectSelector>(As<ifaces::cTSObject>(object)->GetObjectInfo())->GetMaster();
                }
            } else if (p->Flag(5)) {
                const int16_t value = Read(this, p->mAttachScope, p->mAttachId);
                float scaled = static_cast<float>(static_cast<int32_t>(value));
                effect->Event(0xdu, &scaled, 1u);
                const uint16_t entry = static_cast<uint16_t>(p->mTextEntry + 1);
                auto *lang = As<ifaces::cTSBehavior>(entryOwner->GetBehavior());
                Loader text;
                text.Construct(kEffectTextTable, entry, lang->GetPrivateGroup(), 1);
                if (text.empty()) {
                    if (entryOwner->GetFileRef() != nullptr) {
                        cITSObjectFileRef *group = entryOwner->GetFileRef();
                        Loader fallback;
                        fallback.Construct(kEffectTextTable, entry, group->GetGroup(), 1);
                        text.Assign(fallback);
                    }
                    if (text.empty()) {
                        Loader fallback;
                        fallback.Construct(kEffectTextTable, entry, kDefaultGroup, 1);
                        text.Assign(fallback);
                    }
                }
                if (text.text().Strlen() != 0) effect->SetResource(0u, NewStringCopy(text.text())->AsInterface());
            } else if (p->Flag(4)) {
                const int16_t value = Read(this, p->mAttachScope, p->mAttachId);
                ifaces::cITSNeighbor *found = settings->GetNeighbor(static_cast<int32_t>(value), 1u);
                if (found != nullptr) record = As<cITSObjectSelector>(found->GetPersonData());
            } else if (p->Flag(13)) {
                const int16_t value = Read(this, p->mAttachScope, p->mAttachId);
                void *object = byId->FindObject(static_cast<int32_t>(value));
                OutRef iface;
                if (!object) Raise(9);
                if (As<ifaces::cTSObject>(object)->QueryInterface(kPersonIid, &iface.p) == 0) Raise(9);
                const bool first = DataWord(this, 4) == 0;
                const int32_t index = DataWord(this, 5);
                ifaces::cITSWantSimulator *registry = As<ifaces::cITSGlobals>(TSGlobals())->GetWantFearService();
                if (registry != nullptr) {
                    const uint32_t kindWord = As<ifaces::cITSPerson>(iface.p)->GetSimRow();
                    const auto *list = static_cast<const WantInstanceVec *>(first ? registry->GetWantList(kindWord)
                                                                                  : registry->GetFearList(kindWord));
                    if (!(static_cast<uint32_t>(index) < list->Size())) Raise(2);
                    cITSWantInstance *item = list->mFirst[index];
                    if (item != nullptr) {
                        uint8_t found = 0;
                        bool claimed = false;
                        OutRef g1;
                        OutRef g2;
                        Text h;
                        cIGZUnknown *thumbObj = UIServiceManager()->GetService3();
                        if (thumbObj != nullptr) {
                            auto *thumbnails = As<ifaces::cITSUIThumbnailService>(thumbObj);
                            auto *owner = As<cITSObjectSelector>(item->GetTargetSelector());
                            if (owner != nullptr) {
                                if (owner->IsPortalType()) {
                                    claimed = true;
                                    g1.Reset();
                                    thumbnails->GetSelectorThumbnail(owner, kIidDialog, &g1.p);
                                } else {
                                    g1.Reset();
                                    thumbnails->GetObjectSelectorThumbnail(&found, owner, kIidDialog, &g1.p, 0u);
                                }
                                h.mText.Sprintf(kFormatBalloon, static_cast<uint32_t>(owner->GetGUID()));
                            } else {
                                const cGZPersistResourceKey key = item->GetPrimaryIcon();
                                h.mText.Sprintf(kFormatBalloonKey, key.group, key.instance);
                                g1.Reset();
                                const cGZPersistResourceKey lookup = item->GetPrimaryIcon();
                                found = thumbnails->GetKeyThumbnail(&lookup, kIidDialog, &g1.p) ? 1u : 0u;
                            }
                            g2.Reset();
                            const cGZPersistResourceKey second = item->GetSecondaryIcon();
                            thumbnails->GetKeyThumbnail(&second, kIidDialog, &g2.p);
                            if (g2.p != nullptr) {
                                Text pair;
                                const cGZPersistResourceKey secondaryKey = item->GetSecondaryIcon();
                                pair.mText.Sprintf(kFormatPair, secondaryKey.group, secondaryKey.instance);
                                h.AppendText(pair);
                            }
                            cTSUIPaintLayers layers;
                            layers.push_back(cTSUIPaintLayer{static_cast<cIGZUnknown *>(g1.p), claimed, 1.0f, 1, 4});
                            layers.push_back(cTSUIPaintLayer{static_cast<cIGZUnknown *>(g2.p), false, 0.61f, 2, 5});
                            const uint32_t handle = PaintingService()->ComposeLayers(layers, h.mText.AsInterface(), claimed);
                            TextureHandle tag(static_cast<int32_t>(handle));
                            if (!tag.Invalid()) effect->SetResource(0u, NewStringCopy(h.mText)->AsInterface());
                        }
                    }
                }
            }
            if (record != nullptr) {
                Text text;
                ifaces::cITSObjectDefinition *info = record->GetDefinition();
                int32_t value = info->GetField(kThumbnailOptionField);
                if (p->Flag(11)) value = DataWord(this, 6);
                const uint32_t handle =
                    PaintingService()->CreateThumbnailTexture(text.mText.AsInterface(), record, p->Flag(9), static_cast<uint32_t>(value));
                TextureHandle tag(static_cast<int32_t>(handle));
                if (!tag.Invalid()) effect->SetResource(0u, NewStringCopy(text.mText)->AsInterface());
            }
            effect->SetResource(3u, static_cast<cIGZUnknown *>(target));
        }
    }
    return 1;
}
