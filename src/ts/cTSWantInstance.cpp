// cTSWantInstance: one active or remembered want/fear instance (0x3c bytes, 2-face MI standalone shape).
// See src/ts/cTSWantInstance.h for layout, vtables, and slot map.
#include "ts/cTSWantInstance.h"

#include "app/AppInit.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/TokenLanguage.h"
#include "ifaces/TokenLanguageService.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "ifaces/cIGZPersistResourceManager.h"
#include "ifaces/cITSBehavior.h"
#include "ifaces/cITSBehaviorConstants.h"
#include "ifaces/cITSDataTables.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSStringSet.h"
#include "ifaces/cITSWantSimulator.h"
#include "ifaces/cTSObject.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZString.h"
#include "ts/DataTableValue.h"
#include "ts/cTSString.h"
#include "ts/cTSWantDefinition.h"
#include "ts/cTSWantNode.h"

#include <new>

namespace {

constexpr uint32_t kWantStringGroup = 0x7f96c284u;
constexpr uint32_t kWantIconType = 0x856ddbacu;
constexpr uint32_t kWantIconGroup = 0x499db772u;
constexpr uint32_t kCtssResourceType = 0x43545353u; // 'CTSS'
constexpr uint32_t kStringSetIid = 0xfb4cb0deu;
constexpr uint32_t kBehaviorConstantsIid = 0x5b267c89u;
constexpr uint32_t kWantInstanceVersion = 10;
constexpr uint16_t kFemaleJobTitleEntryOffset = 20;

// Owned static pool accessor (avoids bare ts2_rva_* in logic).
inline rz::cRZFastAllocator<rz::pooled::cTSWantInstance> &WantInstancePool()
{
    return ts2_rva_1015d58;
}

// RAII wrapper for cTSString (still a struct with Construct/Destruct).
struct ScopedTSString {
    cTSString value;
    ScopedTSString(uint16_t table, uint16_t entry, uint32_t group, uint32_t resourceType)
    {
        value.Construct(table, entry, group, resourceType);
    }
    ~ScopedTSString() { value.Destruct(); }
    ScopedTSString(const ScopedTSString &) = delete;
    ScopedTSString &operator=(const ScopedTSString &) = delete;
};

// RAII wrapper for WantGetSkillDisplayName (which constructs a cRZString in-place).
struct ScopedSkillName {
    union {
        cRZString value;
    };
    explicit ScopedSkillName(int16_t skillId) { WantGetSkillDisplayName(&value, skillId); }
    ~ScopedSkillName() { value.~cRZString(); }
    ScopedSkillName(const ScopedSkillName &) = delete;
    ScopedSkillName &operator=(const ScopedSkillName &) = delete;
};

inline ifaces::cITSGlobals *GetTSGlobals()
{
    return reinterpret_cast<ifaces::cITSGlobals *>(TSGlobals());
}

inline cITSWantSimulator *GetWantSimulator(ifaces::cITSGlobals *globals)
{
    return globals ? reinterpret_cast<cITSWantSimulator *>(globals->GetWantFearService()) : nullptr;
}

inline ifaces::cITSObjectSelector *ResolveMasterSelector(ifaces::cITSObjectSelector *selector)
{
    if (selector && selector->GetMaster()) {
        return reinterpret_cast<ifaces::cITSObjectSelector *>(selector->GetMaster());
    }
    return selector;
}

inline cGZPersistResourceKey EmptyIconKey(uint32_t instance = 0)
{
    return {kWantIconType, kWantIconGroup, instance, 0};
}

inline cGZPersistResourceKey ToResourceKey(const WantResourceKey &key)
{
    return {key.type, key.group, key.instance, key.resource};
}

inline void ReplaceToken(cRZString &target, const char *token, const cRZString &replacement)
{
    cRZString needle(token);
    WantReplaceAll(&target, &needle, &replacement);
}

inline uint32_t MapLegacyObjectGuid(int16_t legacyId)
{
    switch (legacyId) {
    case 1: return 0xd05fdb91u;
    case 2: return 0x905fdbb5u;
    case 3: return 0x505fdbc6u;
    case 4: return 0xb05fdc1bu;
    case 5: return 0x505fdc28u;
    case 6: return 0x105fdc52u;
    case 7: return 0x705fdc8fu;
    case 8: return 0x305fdc9fu;
    default: return 0;
    }
}

inline uint32_t LevelBadgeIconInstance(int16_t level)
{
    if (level <= 0) return 0;
    if (level < 10) {
        static constexpr uint32_t kLevelIcons[10] = {
            0,           0xc0050411u, 0xc0050412u, 0xc0050415u, 0xc0050420u,
            0xc0050425u, 0xc0050430u, 0xc0050435u, 0xc0050440u, 0xc0050445u,
        };
        return kLevelIcons[level];
    }
    if (level == 10) return 0xc0050450u;
    if (level == 20) return 0xc0050455u;
    if (level == 50) return 0xc0050460u;
    return 0;
}

} // namespace

// ---- Formatting & lookup helpers ----

// 0x550150 (__cdecl): formats a Simoleon amount using the current language service, falling back to "$%d".
cRZString *__cdecl WantFormatCurrency(int32_t value)
{
    static cRZString sCurrency;
    auto *langSvc = reinterpret_cast<ifaces::TokenLanguageService *>(appinit::GetLanguageService());
    if (langSvc && langSvc->GetLanguage(0)) {
        auto *symbol = new cRZString();
        symbol->AddRef();
        symbol->FromChar("\xc2\xa7");
        auto *lang = reinterpret_cast<ifaces::TokenLanguageService *>(appinit::GetLanguageService())->GetLanguage(0);
        const bool ok = lang->FormatCurrency(value, value >> 31, &sCurrency, symbol);
        symbol->Release();
        if (ok) return &sCurrency;
    }
    sCurrency.Sprintf("$%d", value);
    return &sCurrency;
}

// 0x5502e0 (__cdecl): formats a signed integer using the current language service, falling back to "%d".
cRZString *__cdecl WantFormatInteger(int32_t value)
{
    static cRZString sInteger;
    auto *langSvc = reinterpret_cast<ifaces::TokenLanguageService *>(appinit::GetLanguageService());
    if (langSvc && langSvc->GetLanguage(0)) {
        auto *lang = reinterpret_cast<ifaces::TokenLanguageService *>(appinit::GetLanguageService())->GetLanguage(0);
        if (lang->FormatInteger(value, value >> 31, &sInteger)) return &sInteger;
    }
    sInteger.Sprintf("%d", value);
    return &sInteger;
}

// 0x5508f0 (__cdecl): replaces every occurrence of `needle` in `target` with `replacement`. Returns whether any matched.
bool __cdecl WantReplaceAll(cRZString *target, const cRZString *needle, const cRZString *replacement)
{
    int32_t pos = target->Find(*needle, 0, false);
    if (pos == -1) return false;
    do {
        target->mString.replace(static_cast<size_t>(pos), needle->mString.size(), replacement->mString.c_str(),
                                replacement->mString.size());
        pos = target->Find(*needle, 0, false);
    } while (pos != -1);
    return true;
}

// 0x496af0 (__cdecl): constructs `out` in-place with the localized display name of a skill (table 0x88), or empty.
cRZString *__cdecl WantGetSkillDisplayName(cRZString *out, int16_t skillId)
{
    uint16_t entry = 0;
    switch (skillId) {
    case 9: entry = 1; break;
    case 10: entry = 2; break;
    case 11: entry = 4; break;
    case 12: entry = 3; break;
    case 15: entry = 7; break;
    case 17: entry = 5; break;
    case 18: entry = 6; break;
    default:
        return ::new (out) cRZString();
    }
    ScopedTSString loaded(0x88, entry, kWantStringGroup, cTSString::kStringTableType);
    return ::new (out) cRZString(loaded.value.mString, 0, 0xffffffffu);
}

// ---- Pool allocation & lifecycle ----

// 0x54e570
void *cTSWantInstance::operator new(size_t /*size*/)
{
    return WantInstancePool().Alloc();
}

// 0x54e5a0
void cTSWantInstance::operator delete(void *block)
{
    if (block) WantInstancePool().Free(block);
}

// 0x54e490: default constructor (leaves mWeight uninitialised, as in the original).
cTSWantInstance::cTSWantInstance()
    : mRefCount(0), mSimId(0), mGuid(0), mParam{}, mWantNode(nullptr), mParentInstance(nullptr), mId(0), mScore(0),
      mInfluence(0), mFlags(0)
{
}

// 0x54e2b0: parameterised constructor (leaves mWeight uninitialised, as in the original).
cTSWantInstance::cTSWantInstance(int16_t simId, uint32_t guid, const WantInstanceParam *param, cITSWantNode *wantNode,
                                 cITSWantInstance *parentInstance)
    : mRefCount(0), mSimId(simId), mGuid(guid), mParam(*param), mWantNode(wantNode), mParentInstance(parentInstance),
      mId(0), mScore(0), mInfluence(0), mFlags(0)
{
    if (mWantNode) mWantNode->AddRef();
    if (mParentInstance) mParentInstance->AddRef();

    if (mWantNode) {
        mScore = mWantNode->GetScore();
        mInfluence = mWantNode->GetInfluence();
    } else {
        auto *wantSim = GetWantSimulator(GetTSGlobals());
        auto *def = wantSim ? reinterpret_cast<cITSWantDefinition *>(wantSim->GetWantDefinition(mGuid)) : nullptr;
        if (def) {
            mScore = def->GetScore();
            mInfluence = def->GetInfluence();
        } else {
            mScore = 0;
            mInfluence = 0;
        }
    }
}

// 0x54e3c0: clone constructor (copies identity/param/id from `other`, takes new node/parent, leaves mWeight untouched).
cTSWantInstance::cTSWantInstance(cITSWantInstance *other, cITSWantNode *wantNode, cITSWantInstance *parentInstance)
    : mRefCount(0), mSimId(other->GetSimId()), mGuid(other->GetGuid()), mParam(*other->GetParam()), mWantNode(wantNode),
      mParentInstance(parentInstance), mFlags(0)
{
    if (mWantNode) mWantNode->AddRef();
    if (mParentInstance) mParentInstance->AddRef();

    mId = other->GetId();
    mScore = mWantNode->GetScore();
    mInfluence = mWantNode->GetInfluence();
}

// 0x54e6a0 (slot 41)
cTSWantInstance::~cTSWantInstance()
{
    if (mParentInstance) mParentInstance->Release();
    if (mWantNode) mWantNode->Release();
}

// ---- cIGZUnknown ----

// 0x5503c0 (slot 0; +4 thunk 0x550409)
bool cTSWantInstance::QueryInterface(uint32_t iid, void **out)
{
    if (iid == 1 || iid == kIid) {
        *out = static_cast<cITSWantInstance *>(this);
        AddRef();
        return true;
    }
    if (iid == kSerializableIid) {
        *out = static_cast<cIGZSerializable *>(this);
        AddRef();
        return true;
    }
    return false;
}

// folded 0x145260 (slot 1; +4 thunk 0x1448e9)
uint32_t cTSWantInstance::AddRef()
{
    return static_cast<uint32_t>(++mRefCount);
}

// 0x550690 (slot 2; +4 thunk 0x5506aa)
uint32_t cTSWantInstance::Release()
{
    if (mRefCount > 1) {
        return static_cast<uint32_t>(--mRefCount);
    }
    delete this;
    return 0;
}

// ---- cITSWantInstance (+0) ----

// 0x54fe40 (slot 3)
bool cTSWantInstance::Equals(cITSWantInstance *other)
{
    if (mSimId != other->GetSimId()) return false;
    if (mGuid != other->GetGuid()) return false;
    const WantInstanceParam *otherParam = other->GetParam();
    if (mParam.kind != otherParam->kind) return false;

    switch (mParam.kind) {
    case 0:
        return mParam.extra == otherParam->extra;
    case 1:
    case 4:
        return static_cast<int16_t>(mParam.value) == static_cast<int16_t>(otherParam->value) &&
               mParam.extra == otherParam->extra;
    case 2:
    case 3:
    case 5:
    case 6:
        return mParam.value == otherParam->value && mParam.extra == otherParam->extra;
    default:
        return false;
    }
}

// 0x54ff90 (slot 4)
bool cTSWantInstance::MatchesEvent(const cTSWantInstance *event)
{
    if (mSimId != event->mSimId) return false;
    if (mGuid != event->mGuid) return false;

    cITSWantDefinition *def = GetDefinition();
    bool valueMatched = true;

    switch (mParam.kind) {
    case 0:
        return WantCompareIntegers(def->GetIntegerOperator(), static_cast<int32_t>(event->mParam.extra),
                                   static_cast<int32_t>(mParam.extra));
    case 1: {
        const int16_t wantSim = static_cast<int16_t>(mParam.value);
        if (wantSim != 0 && wantSim != static_cast<int16_t>(event->mParam.value)) return false;
        return WantCompareIntegers(def->GetIntegerOperator(), static_cast<int32_t>(event->mParam.extra),
                                   static_cast<int32_t>(mParam.extra));
    }
    case 2:
        if (mParam.value != 0 && event->mParam.value != 0 && mParam.value != event->mParam.value) return false;
        return WantCompareIntegers(def->GetIntegerOperator(), static_cast<int32_t>(event->mParam.extra),
                                   static_cast<int32_t>(mParam.extra));
    case 3:
        if (mParam.value != 0) {
            if (event->mParam.kind == 2) {
                auto *defTable = GetTSGlobals()->GetObjectDefTable();
                auto *selector =
                    reinterpret_cast<ifaces::cITSObjectSelector *>(defTable->FindRecord(event->mParam.value));
                if (!selector) return false;
                selector = ResolveMasterSelector(selector);
                const uint32_t category = static_cast<uint32_t>(selector->GetDefinition()->GetField(0x2f));
                if (mParam.value != category) return false;
            } else if (event->mParam.kind == 3) {
                return mParam.value == event->mParam.value;
            }
        }
        return WantCompareIntegers(def->GetIntegerOperator(), static_cast<int32_t>(event->mParam.extra),
                                   static_cast<int32_t>(mParam.extra));
    case 4: {
        const int16_t wantSkill = static_cast<int16_t>(mParam.value);
        if (wantSkill != 0) valueMatched = (wantSkill == static_cast<int16_t>(event->mParam.value));
        break;
    }
    case 5:
    case 6:
        if (mParam.value != 0) valueMatched = (mParam.value == event->mParam.value);
        break;
    default:
        return false;
    }

    if (mParam.extra == 0) return valueMatched;
    return valueMatched && mParam.extra == event->mParam.extra;
}

// 0x54fee0 (slot 5)
bool cTSWantInstance::IsMoreGeneralThan(cITSWantInstance *other)
{
    const WantInstanceParam *otherParam = other->GetParam();
    if (mGuid != other->GetGuid() || mParam.kind != otherParam->kind) return false;

    switch (mParam.kind) {
    case 0:
        break;
    case 1:
    case 4:
        if (static_cast<int16_t>(mParam.value) == 0 && static_cast<int16_t>(otherParam->value) != 0) return true;
        break;
    case 2:
    case 3:
    case 5:
    case 6:
        if (mParam.value == 0 && otherParam->value != 0) return true;
        break;
    default:
        return false;
    }
    return mParam.extra == 0 && otherParam->extra != 0;
}

// 0x54e790 (slot 6)
void cTSWantInstance::FormatDescription(cIGZString *out, bool includeScore, char scoreSep, char influenceSep)
{
    cITSWantDefinition *def = GetDefinition();
    if (!def) {
        cRZString empty;
        out->Copy(empty);
        return;
    }

    cRZString text;
    def->GetString(3, &text);

    switch (mParam.kind) {
    case 0: {
        const int32_t scaled = def->GetIntegerMultiplier() * static_cast<int32_t>(mParam.extra);
        cRZString valueStr(*WantFormatInteger(scaled), 0, 0xffffffffu);
        cRZString moneyStr(*WantFormatCurrency(scaled), 0, 0xffffffffu);
        def->GetString(1, &text);
        cRZString valueTok("$Value");
        const bool replacedVal = WantReplaceAll(&text, &valueTok, &valueStr);
        cRZString moneyTok("$Money");
        const bool replacedMoney = WantReplaceAll(&text, &moneyTok, &moneyStr);
        if (!replacedVal && !replacedMoney) {
            def->GetString(3, &text);
        }
        break;
    }
    case 1: {
        auto *nbr = GetTSGlobals()->GetNeighborManager()->GetNeighbor(static_cast<int16_t>(mParam.value), 1);
        auto *selector = nbr ? reinterpret_cast<ifaces::cITSObjectSelector *>(nbr->GetPersonData()) : nullptr;
        if (selector) {
            selector = ResolveMasterSelector(selector);
            cRZString nbrName;
            selector->CopyCatalogName(&nbrName);
            const int32_t scaled = def->GetIntegerMultiplier() * static_cast<int32_t>(mParam.extra);
            cRZString valueStr(*WantFormatInteger(scaled), 0, 0xffffffffu);
            cRZString moneyStr(*WantFormatCurrency(scaled), 0, 0xffffffffu);
            const int16_t gender = static_cast<int16_t>(nbr->GetAttribute(0x41));
            def->GetString(gender != 0 ? 2u : 1u, &text);
            ReplaceToken(text, "$Neighbor", nbrName);
            ReplaceToken(text, "$Value", valueStr);
            ReplaceToken(text, "$Money", moneyStr);
        }
        break;
    }
    case 2: {
        auto *globals = GetTSGlobals();
        auto *selector =
            reinterpret_cast<ifaces::cITSObjectSelector *>(globals->GetObjectDefTable()->FindRecord(mParam.value));
        if (selector) {
            selector = ResolveMasterSelector(selector);
            cRZString objName;
            selector->CopyCatalogName(&objName);
            const int32_t scaled = def->GetIntegerMultiplier() * static_cast<int32_t>(mParam.extra);
            cRZString valueStr(*WantFormatInteger(scaled), 0, 0xffffffffu);
            cRZString moneyStr(*WantFormatCurrency(scaled), 0, 0xffffffffu);
            const int16_t category = static_cast<int16_t>(selector->GetDefinition()->GetField(0x2f));
            auto *wantSim = globals->GetWantFearService();
            cRZString singular;
            wantSim->GetWantText(category, 1, &singular);
            cRZString plural;
            wantSim->GetWantText(category, 2, &plural);
            def->GetString(1, &text);
            ReplaceToken(text, "$ObjectTypePlural", plural);
            ReplaceToken(text, "$ObjectType", singular);
            ReplaceToken(text, "$Object", objName);
            ReplaceToken(text, "$Value", valueStr);
            ReplaceToken(text, "$Money", moneyStr);
        }
        break;
    }
    case 3:
        if (mParam.value != 0) {
            auto *wantSim = GetTSGlobals()->GetWantFearService();
            const int16_t category = static_cast<int16_t>(mParam.value);
            cRZString singular;
            wantSim->GetWantText(category, 1, &singular);
            cRZString plural;
            wantSim->GetWantText(category, 2, &plural);
            const int32_t scaled = def->GetIntegerMultiplier() * static_cast<int32_t>(mParam.extra);
            cRZString valueStr(*WantFormatInteger(scaled), 0, 0xffffffffu);
            cRZString moneyStr(*WantFormatCurrency(scaled), 0, 0xffffffffu);
            def->GetString(1, &text);
            ReplaceToken(text, "$ObjectTypePlural", plural);
            ReplaceToken(text, "$ObjectType", singular);
            ReplaceToken(text, "$Value", valueStr);
            ReplaceToken(text, "$Money", moneyStr);
        }
        break;
    case 4: {
        ScopedSkillName skillName(static_cast<int16_t>(mParam.value));
        if (!skillName.value.mString.empty()) {
            cRZString levelStr(*WantFormatInteger(static_cast<int32_t>(mParam.extra)), 0, 0xffffffffu);
            def->GetString(1, &text);
            ReplaceToken(text, "$Skill", skillName.value);
            ReplaceToken(text, "$Level", levelStr);
        }
        break;
    }
    case 5: {
        auto *globals = GetTSGlobals();
        auto *nbr = globals->GetNeighborManager()->GetNeighbor(mSimId, 1);
        auto *selector = nbr ? reinterpret_cast<ifaces::cITSObjectSelector *>(nbr->GetPersonData()) : nullptr;
        if (selector) {
            selector = ResolveMasterSelector(selector);
            cRZString nbrName;
            selector->CopyCatalogName(&nbrName);
            const uint16_t gender = nbr->GetAttribute(0x41);
            auto *careerObj = globals->GetObjectTable()->FindObjectWithGuid(mParam.value);
            if (careerObj) {
                cRZString careerName;
                auto *careerSel = reinterpret_cast<ifaces::cITSObjectSelector *>(careerObj->GetObjectInfo());
                careerSel->CopyCatalogName(&careerName);
                uint16_t entry = static_cast<uint16_t>(mParam.extra * 2);
                const uint32_t group =
                    reinterpret_cast<ifaces::cITSObjectSelector *>(careerObj->GetObjectInfo())->GetGroup();
                if (static_cast<int16_t>(gender) != 0) entry = static_cast<uint16_t>(entry + kFemaleJobTitleEntryOffset);
                ScopedTSString jobTitle(0x93, entry, group, cTSString::kStringTableType);
                cRZString levelStr(*WantFormatInteger(static_cast<int32_t>(mParam.extra)), 0, 0xffffffffu);
                def->GetString(1, &text);
                ReplaceToken(text, "$CareerTrack", careerName);
                ReplaceToken(text, "$JobTitle", jobTitle.value.mString);
                ReplaceToken(text, "$Level", levelStr);
            }
        }
        break;
    }
    case 6: {
        auto *selector =
            reinterpret_cast<ifaces::cITSObjectSelector *>(GetTSGlobals()->GetObjectDefTable()->FindRecord(mParam.value));
        if (selector) {
            auto *resMgr = reinterpret_cast<ifaces::cIGZPersistResourceManager *>(
                CachedServiceGetter<ts2_rva_10faf6c, 0x056b906eu, 0x9af5e924u>());
            cGZPersistResourceKey key{kCtssResourceType, selector->GetGroup(), 2000, 0};
            void *rawStrSet = nullptr;
            if (static_cast<uint8_t>(resMgr->GetPrivateResource(&key, kStringSetIid, &rawStrSet, 0, 0)) != 0) {
                static_cast<ifaces::cITSStringSet *>(rawStrSet)->GetStringInto(
                    &text, static_cast<uint32_t>(static_cast<int32_t>(mParam.extra)), -1);
            }
            if (rawStrSet) static_cast<ifaces::cITSStringSet *>(rawStrSet)->Release();
        }
        break;
    }
    default:
        break;
    }

    if (!includeScore) {
        out->Copy(text);
        return;
    }

    cRZString scorePart;
    if (mScore != 0) {
        cRZString numStr(*WantFormatInteger(mScore), 0, 0xffffffffu);
        if (mScore > 0 && numStr.Find("+", 0, true) == -1) {
            numStr.mString = "+" + numStr.mString;
        }
        ScopedTSString label(0x9f, 0x0e, kWantStringGroup, cTSString::kStringTableType);
        scorePart.Sprintf("%s %s", numStr.ToChar(), label.value.mString.ToChar());
    }

    cRZString influencePart;
    if (mInfluence != 0) {
        cRZString numStr(*WantFormatInteger(mInfluence), 0, 0xffffffffu);
        if (mInfluence > 0 && numStr.Find("+", 0, true) == -1) {
            numStr.mString = "+" + numStr.mString;
        }

        auto *selected = GetTSGlobals()->GetObjectTable()->GetSelectedPerson();
        if (selected) {
            const int16_t selectedSimId = static_cast<int16_t>(selected->GetPersonData(0x1f, 1));
            auto *nbr = GetTSGlobals()->GetNeighborManager()->GetNeighbor(selectedSimId, 1);
            auto *dataTables = nbr ? nbr->GetDataTables(1) : nullptr;
            if (dataTables) {
                bool hasBoundless = false;
                {
                    const DataTableValue key("Boundless Influence");
                    if (dataTables->HasEntry(1, &key) && dataTables->GetBoolEntry(1, "Boundless Influence")) {
                        hasBoundless = true;
                    }
                }
                if (hasBoundless) {
                    auto *simObj = selected->GetSimObject();
                    auto *simSel = reinterpret_cast<ifaces::cITSObjectSelector *>(simObj->GetObjectInfo());
                    auto *behavior = reinterpret_cast<ifaces::cITSBehavior *>(simSel->GetBehavior());
                    void *rawConstants = nullptr;
                    behavior->GetConstants(0x156, kBehaviorConstantsIid, &rawConstants);
                    auto *constants = static_cast<ifaces::cITSBehaviorConstants *>(rawConstants);
                    const int16_t bonus = constants->GetConstant(0x0f);
                    cRZString bonusNum(*WantFormatInteger(static_cast<int32_t>(bonus)), 0, 0xffffffffu);
                    ScopedTSString bonusFmt(0xd8, 0x3c, kWantStringGroup, cTSString::kStringTableType);
                    cRZString formattedBonus;
                    formattedBonus.Sprintf(bonusFmt.value.mString.ToChar(), bonusNum.ToChar());
                    numStr.mString = numStr.mString + "(" + formattedBonus.mString + ")";
                    if (constants) constants->Release();
                }
            }
        }

        ScopedTSString label(0x9f, 0x0d, kWantStringGroup, cTSString::kStringTableType);
        influencePart.Sprintf("%s %s", numStr.ToChar(), label.value.mString.ToChar());
    }

    cRZString result;
    if (mScore == 0) {
        if (mInfluence != 0) {
            result.Sprintf("%s%c%s", text.ToChar(), static_cast<int>(scoreSep), influencePart.ToChar());
        } else {
            result.mString = text.mString;
        }
    } else if (mInfluence == 0) {
        result.Sprintf("%s%c%s", text.ToChar(), static_cast<int>(scoreSep), scorePart.ToChar());
    } else {
        result.Sprintf("%s%c%s%c%s", text.ToChar(), static_cast<int>(scoreSep), scorePart.ToChar(),
                       static_cast<int>(influenceSep), influencePart.ToChar());
    }
    out->Copy(result);
}

// 0x54fab0 (slot 7)
void cTSWantInstance::GetTooltipString(cIGZString *out)
{
    GetDefinition()->GetString(4, out);
}

// 0x54fb90 (slot 8)
cGZPersistResourceKey cTSWantInstance::GetPrimaryIcon()
{
    if (mParam.kind == 3) {
        WantResourceKey key{};
        GetWantSimulator(GetTSGlobals())->KeyFirst(&key, static_cast<int16_t>(mParam.value));
        if (key.instance != 0) return ToResourceKey(key);
    }
    if (cITSWantDefinition *def = GetDefinition()) {
        return *def->GetPrimaryIcon();
    }
    return EmptyIconKey();
}

// 0x54fc30 (slot 9)
cGZPersistResourceKey cTSWantInstance::GetSecondaryIcon()
{
    if (mParam.kind == 3) {
        WantResourceKey key{};
        GetWantSimulator(GetTSGlobals())->KeySecond(&key, static_cast<int16_t>(mParam.value));
        if (key.instance != 0) return ToResourceKey(key);
    }

    bool hasIcon = false;
    switch (mParam.kind) {
    case 0:
        hasIcon = true;
        break;
    case 1:
        hasIcon = static_cast<int16_t>(mParam.value) != 0;
        break;
    case 2:
    case 3:
    case 5:
    case 6:
        hasIcon = mParam.value != 0 || mParam.extra != 0;
        break;
    case 4:
        hasIcon = static_cast<int16_t>(mParam.value) != 0 || mParam.extra != 0;
        break;
    default:
        break;
    }

    if (hasIcon) {
        if ((mParam.kind == 4 || mParam.kind == 5) && mParam.extra > 0) {
            if (const uint32_t badge = LevelBadgeIconInstance(mParam.extra)) {
                return EmptyIconKey(badge);
            }
        }
        if (cITSWantDefinition *def = GetDefinition()) {
            return *def->GetSecondaryIcon();
        }
    }
    return EmptyIconKey();
}

// 0x54fdf0 (slot 10)
int32_t cTSWantInstance::GetLevel()
{
    return mParam.kind == 6 ? static_cast<int32_t>(mParam.extra) : 0;
}

// folded 0x433660 (slot 11)
int16_t cTSWantInstance::GetSimId()
{
    return mSimId;
}

// 0x54fe00 (slot 12)
cITSWantDefinition *cTSWantInstance::GetDefinition()
{
    if (auto *wantSim = GetWantSimulator(GetTSGlobals())) {
        return reinterpret_cast<cITSWantDefinition *>(wantSim->GetWantDefinition(mGuid));
    }
    return nullptr;
}

// folded 0x149cf0 (slot 13)
uint32_t cTSWantInstance::GetGuid()
{
    return mGuid;
}

// folded 0x23e5c0 (slot 14)
WantInstanceParam *cTSWantInstance::GetParam()
{
    return &mParam;
}

// 0x54fad0 (slot 15)
int16_t cTSWantInstance::GetParamSimId()
{
    return mParam.kind == 1 ? static_cast<int16_t>(mParam.value) : 0;
}

// 0x54fae0 (slot 16)
uint32_t cTSWantInstance::GetParamGuid()
{
    if (mParam.kind == 2 || mParam.kind == 5 || mParam.kind == 6) return mParam.value;
    return 0;
}

// 0x54fb00 (slot 17)
ifaces::cITSObjectSelector *cTSWantInstance::GetTargetSelector()
{
    ifaces::cITSObjectSelector *selector = nullptr;
    switch (mParam.kind) {
    case 1: {
        auto *nbr = GetTSGlobals()->GetNeighborManager()->GetNeighbor(static_cast<int16_t>(mParam.value), 1);
        if (!nbr) return nullptr;
        selector = reinterpret_cast<ifaces::cITSObjectSelector *>(nbr->GetPersonData());
        break;
    }
    case 2:
    case 5:
    case 6:
        selector = reinterpret_cast<ifaces::cITSObjectSelector *>(
            GetTSGlobals()->GetObjectDefTable()->FindRecord(mParam.value));
        break;
    default:
        return nullptr;
    }
    return ResolveMasterSelector(selector);
}

// folded 0x147770 (slot 18)
int32_t cTSWantInstance::GetScore()
{
    return mScore;
}

// folded 0x1457d0 (slot 19)
int32_t cTSWantInstance::GetInfluence()
{
    return mInfluence;
}

// folded 0x15e550 (slot 20)
cITSWantNode *cTSWantInstance::GetWantNode()
{
    return mWantNode;
}

// folded 0x15e970 (slot 21)
cITSWantInstance *cTSWantInstance::GetParentInstance()
{
    return mParentInstance;
}

// 0x54fed0 (slot 22)
bool cTSWantInstance::IsLocked()
{
    return (mFlags & 1u) != 0;
}

// folded 0x54fe30 (slot 23)
bool cTSWantInstance::HasId()
{
    return mId != 0;
}

// folded 0x15f390 (slot 24)
uint32_t cTSWantInstance::GetId()
{
    return mId;
}

// folded 0x54fc20 (slot 25)
float cTSWantInstance::GetWeight()
{
    return mWeight;
}

// 0x5503a0 (slot 26)
int32_t cTSWantInstance::GetCheckState()
{
    if ((mFlags & 2u) == 0) return 0;
    return (mFlags & 4u) != 0 ? 1 : 2;
}

// 0x54ff80 (slot 27)
bool cTSWantInstance::IsFulfilled()
{
    return (mFlags & 8u) != 0;
}

// 0x550820 (slot 28)
bool cTSWantInstance::IsTransient()
{
    return (mFlags & 0x10u) != 0;
}

// 0x5506f0 (slot 29)
void cTSWantInstance::SetLocked(bool locked)
{
    if (locked) {
        mFlags |= 1u;
    } else {
        mFlags &= static_cast<uint8_t>(~1u);
    }
}

// 0x550710 (slot 30)
void cTSWantInstance::SetParamSimId(int16_t simId)
{
    if (mParam.kind == 1) {
        mParam.value = (mParam.value & 0xffff0000u) | static_cast<uint16_t>(simId);
    }
}

// folded 0x435620 (slot 31)
void cTSWantInstance::SetSimId(int16_t simId)
{
    mSimId = simId;
}

// folded 0x1f9ac0 (slot 32)
void cTSWantInstance::SetId(uint32_t id)
{
    mId = id;
}

// folded 0x550760 (slot 33)
void cTSWantInstance::SetWeight(float weight)
{
    mWeight = weight;
}

// folded 0x2108e0 (slot 34)
void cTSWantInstance::SetScore(int32_t score)
{
    mScore = score;
}

// folded 0x5506e0 (slot 35)
void cTSWantInstance::SetInfluence(int32_t influence)
{
    mInfluence = influence;
}

// folded 0x1f0ea0 (slot 36)
void cTSWantInstance::SetWantNode(cITSWantNode *node)
{
    if (node == mWantNode) return;
    if (node) node->AddRef();
    cITSWantNode *old = mWantNode;
    mWantNode = node;
    if (old) old->Release();
}

// 0x5506c0 (slot 37)
void cTSWantInstance::ClearParentInstance()
{
    if (cITSWantInstance *old = mParentInstance) {
        mParentInstance = nullptr;
        old->Release();
    }
}

// 0x550730 (slot 38)
void cTSWantInstance::SetCheckState(int32_t state)
{
    if (state == 0) {
        mFlags &= static_cast<uint8_t>(~2u);
    } else if (state == 1) {
        mFlags |= 6u;
    } else if (state == 2) {
        mFlags = static_cast<uint8_t>((mFlags & ~4u) | 2u);
    }
}

// 0x550770 (slot 39)
void cTSWantInstance::SetFulfilled(bool fulfilled)
{
    if (fulfilled) {
        mFlags |= 8u;
    } else {
        mFlags &= static_cast<uint8_t>(~8u);
    }
}

// 0x550790 (slot 40)
void cTSWantInstance::SetTransient(bool transient)
{
    if (transient) {
        mFlags |= 0x10u;
    } else {
        mFlags &= static_cast<uint8_t>(~0x10u);
    }
}

// ---- cIGZSerializable (+4) ----

// 0x550830 (slot 3)
bool cTSWantInstance::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(kWantInstanceVersion);
    stream->SetSint16(mSimId);
    stream->SetUint32(mGuid);
    stream->SetUint8(static_cast<uint8_t>(mParam.kind));

    bool writeExtra = true;
    switch (mParam.kind) {
    case 0:
        break;
    case 1:
    case 4:
        stream->SetSint16(static_cast<int16_t>(mParam.value));
        break;
    case 2:
    case 3:
    case 5:
    case 6:
        stream->SetSint32(static_cast<int32_t>(mParam.value));
        break;
    default:
        writeExtra = false;
        break;
    }
    if (writeExtra) {
        stream->SetSint16(mParam.extra);
    }

    stream->SetSint32(static_cast<int32_t>(mId));
    stream->SetSint32(mScore);
    stream->SetSint32(mInfluence);
    stream->SetUint8(mFlags);
    return stream->GetError() == 0;
}

// 0x550420 (slot 4)
bool cTSWantInstance::Read(ifaces::cIGZIStream *stream)
{
    uint32_t version = 0;
    stream->GetUint32(&version);
    if (version > kWantInstanceVersion) return false;

    stream->GetSint16(&mSimId);
    stream->GetUint32(&mGuid);
    uint8_t kind = 0;
    stream->GetUint8(&kind);
    mParam.kind = kind;

    bool readExtra = false;
    switch (mParam.kind) {
    case 0:
        readExtra = (version >= 7);
        break;
    case 1: {
        int16_t low = static_cast<int16_t>(mParam.value);
        stream->GetSint16(&low);
        mParam.value = (mParam.value & 0xffff0000u) | static_cast<uint16_t>(low);
        readExtra = (version >= 8);
        break;
    }
    case 2: {
        int32_t val = static_cast<int32_t>(mParam.value);
        stream->GetSint32(&val);
        mParam.value = static_cast<uint32_t>(val);
        readExtra = (version >= 3);
        break;
    }
    case 3:
        if (version >= 2) {
            int32_t val = static_cast<int32_t>(mParam.value);
            stream->GetSint32(&val);
            mParam.value = static_cast<uint32_t>(val);
        }
        readExtra = (version >= 3);
        break;
    case 4:
        if (version >= 2) {
            int16_t low = static_cast<int16_t>(mParam.value);
            stream->GetSint16(&low);
            mParam.value = (mParam.value & 0xffff0000u) | static_cast<uint16_t>(low);
            readExtra = true;
        }
        break;
    case 5:
        if (version >= 2) {
            int32_t val = static_cast<int32_t>(mParam.value);
            stream->GetSint32(&val);
            mParam.value = static_cast<uint32_t>(val);
            readExtra = true;
        }
        break;
    case 6:
        if (version >= 10) {
            int32_t val = static_cast<int32_t>(mParam.value);
            stream->GetSint32(&val);
            mParam.value = static_cast<uint32_t>(val);
            readExtra = true;
        } else if (version >= 2) {
            int16_t legacyId = 0;
            stream->GetSint16(&legacyId);
            stream->GetSint16(&mParam.extra);
            mParam.value = MapLegacyObjectGuid(legacyId);
        }
        break;
    default:
        break;
    }
    if (readExtra) {
        stream->GetSint16(&mParam.extra);
    }

    if (version < 4) {
        int32_t rawId = 0;
        stream->GetSint32(&rawId);
        mId = static_cast<uint32_t>(rawId) * 2u;
    } else {
        int32_t id = static_cast<int32_t>(mId);
        stream->GetSint32(&id);
        mId = static_cast<uint32_t>(id);
    }

    if (version < 6) {
        if (cITSWantDefinition *def = GetDefinition()) {
            mScore = def->GetScore();
        }
    } else {
        stream->GetSint32(&mScore);
    }

    if (version < 9) {
        if (cITSWantDefinition *def = GetDefinition()) {
            mInfluence = def->GetInfluence();
        }
    } else {
        stream->GetSint32(&mInfluence);
    }

    if (version >= 5) {
        stream->GetUint8(&mFlags);
    }

    return stream->GetError() == 0;
}

// 0x54faa0 (slot 5)
uint32_t cTSWantInstance::GetGZCLSID()
{
    return kClassId;
}

// ---- RVA adapters (constructors & operator new) ----

cTSWantInstance *__fastcall cTSWantInstanceAdapters::ConstructDefault(void *memory, void *)
{
    return ::new (memory) cTSWantInstance();
}

cTSWantInstance *__fastcall cTSWantInstanceAdapters::ConstructParams(void *memory, void *, int16_t simId,
                                                                     uint32_t guid, const WantInstanceParam *param,
                                                                     cITSWantNode *wantNode,
                                                                     cITSWantInstance *parentInstance)
{
    return ::new (memory) cTSWantInstance(simId, guid, param, wantNode, parentInstance);
}

cTSWantInstance *__fastcall cTSWantInstanceAdapters::ConstructClone(void *memory, void *, cITSWantInstance *other,
                                                                    cITSWantNode *wantNode,
                                                                    cITSWantInstance *parentInstance)
{
    return ::new (memory) cTSWantInstance(other, wantNode, parentInstance);
}

void *__cdecl cTSWantInstanceAdapters::Allocate(size_t size)
{
    return cTSWantInstance::operator new(size);
}
