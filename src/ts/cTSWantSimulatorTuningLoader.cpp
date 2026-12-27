// cTSWantSimulatorTuningLoader (lane IL): see the header. Element, attribute, and keyword names are internal XML schema
// tokens stored directly as C++ string literals.
#include "ts/cTSWantSimulatorTuningLoader.h"
#include "ts/cTSPiecewiseFunction.h"
#include "ts/cTSWantDefinition.h"
#include "ts/cTSWantInstance.h"
#include "ts/cTSWantSimulator.h"

#include "gz/cGZExpatXmlParser.h" // the framework parser class (kClassId)
#include "gz/cIGZUnknown.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/PersistResourceManager.h"
#include "ifaces/cGZPersistDBRecord.h"
#include "ifaces/cGZPersistDBSerialRecord.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cTSObject.h"
#include "misc/HexParse.h"
#include "rz/ServiceGetters.h" // GetCachedPersistResourceManager
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "simantics/ServiceRefVector.h"

#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <new>
#include <vector>

static_assert(offsetof(cTSWantSimulatorTuningLoader, mOwner) == 0x04, "mOwner");
static_assert(offsetof(cTSWantSimulatorTuningLoader, mMode) == 0x0c, "mMode");
static_assert(offsetof(cTSWantSimulatorTuningLoader, mLevelKey) == 0x14, "mLevelKey");
static_assert(offsetof(cTSWantSimulatorTuningLoader, mSkills) == 0x18, "mSkills");
static_assert(offsetof(cTSWantSimulatorTuningLoader, mMajorCareers) == 0x30, "mMajorCareers");
static_assert(offsetof(cTSWantSimulatorTuningLoader, mHasCareers) == 0x38, "mHasCareers");

namespace wanttuning {

// Internal XML element names, attribute names, and career type values (originally at 0x1012d28..0x1012e00).
constexpr const char *kWantSimulator = "wantSimulator";
constexpr const char *kInfluence = "influence";
constexpr const char *kInfluenceTuning = "influenceTuning";
constexpr const char *kLifetimeGoals = "lifetimeGoals";
constexpr const char *kLifetimeWants = "lifetimeWants";
constexpr const char *kAspiration = "aspiration";
constexpr const char *kWant = "want";
constexpr const char *kLevels = "levels";
constexpr const char *kLevel = "age";
constexpr const char *kThreshold = "threshold";
constexpr const char *kCategories = "categories";
constexpr const char *kCategory = "category";
constexpr const char *kSkills = "skills";
constexpr const char *kSkill = "skill";
constexpr const char *kBadges = "badges";
constexpr const char *kBadge = "badge";
constexpr const char *kCareers = "careers";
constexpr const char *kCareer = "career";
constexpr const char *kPersonData = "persondata";
// attributes
constexpr const char *kName = "name";
constexpr const char *kGuid = "guid";
constexpr const char *kScore = "score";
constexpr const char *kId = "id";
constexpr const char *kPrimaryIcon = "primaryIcon";
constexpr const char *kSecondaryIcon = "secondaryIcon";
constexpr const char *kStringSet = "stringSet";
constexpr const char *kType = "type";
constexpr const char *kCurve = "curve";
constexpr const char *kObject = "object";
constexpr const char *kNumber = "number";
// career type values
constexpr const char *kAdult = "Adult";
constexpr const char *kMajor = "Major";

bool Is(const char *text, const char *token) { return std::strcmp(text, token) == 0; }

// The aspiration names (attribute `name` of an aspiration element) and their category flags, as the original tests them.
struct Mapping {
    const char *name;
    uint32_t value;
};
constexpr Mapping kAspirations[] = {
    {"Family", 2},     {"Romance", 1},    {"Wealth", 4},         {"Fortune", 4},        {"Reputation", 0x10},
    {"Popularity", 0x10}, {"Knowledge", 0x20}, {"Grow Up", 0x40}, {"PleasureSeeker", 0x80}, {"GrilledCheese", 0x100},
};
// Life stage names (attribute `name` of an age element) and their level keys.
constexpr Mapping kLevelNames[] = {
    {"Baby", 0xd}, {"Toddler", 2}, {"Child", 1}, {"Teen", 3}, {"Adult", 0}, {"Elder", 4},
};
// Threshold names (attribute `name` of a threshold element) and their index in the level's table.
constexpr Mapping kThresholds[] = {
    {"rock bottom", 0}, {"severe failure", 1}, {"neutral", 2}, {"bronze", 3}, {"silver", 4}, {"gold", 5}, {"perfect", 6},
};

// The value of the first mapping whose name is `text`; `previous` when none is.
template <size_t N> uint32_t Map(const Mapping (&map)[N], const char *text, uint32_t previous)
{
    for (const Mapping &m : map)
        if (Is(text, m.name)) return m.value;
    return previous;
}

constexpr uint32_t kLevelCount = 7;                // entries of a level table
constexpr int32_t kLowestScore = -0x50000;         // a threshold's score is clamped to [kLowestScore, kHighestScore]
constexpr int32_t kHighestScore = 0x4fff6;
constexpr int32_t kUnset = int32_t(0x80000000);    // threshold index and score before their attributes
constexpr uint32_t kWantInstanceSize = 0x3c;       // cTSWantInstance (pooled, 0x54e570)
constexpr int32_t kCurveRange = 0x20;
constexpr int32_t kAnySim = -1;

// Object kinds of career objects (cTSObject::GetAttribute(0x3b)).
constexpr int16_t kAdultCareer = 0x20;
constexpr int16_t kTeenElderCareer = 0x2e;
constexpr int16_t kMajorCareer = 0x61;
constexpr uint32_t kKindQuery = 0x3b;

// The tuning record's key and stream interface.
constexpr uint32_t kTuningType = 0xcda53b6f;
constexpr uint32_t kTuningGroup = 0x2d7ee26b;
constexpr uint32_t kStreamIid = 0xc56b8f08;
// The thresholds a level gets when there is no tuning record, and the levels that get them.
constexpr int32_t kDefaultThresholds[kLevelCount] = {-1000, -500, 0, 4000, 8000, 12000, 16000};
constexpr int32_t kDefaultLevelKeys[] = {0, 1, 2, 3, 4, 0xd};

// A piecewise function (cTSPiecewiseFunction): a new one, counted, reset to kCurveRange.
struct CurvePoint {
    float x;
    float y;
};
cITSPiecewiseFunction *NewCurve()
{
    auto *const memory = static_cast<cTSPiecewiseFunction *>(::operator new(sizeof(cTSPiecewiseFunction)));
    auto *const curve = cTSPiecewiseFunctionAdapters::Construct(memory, nullptr);
    curve->AddRef();
    curve->Clear();
    curve->Reset(kCurveRange);
    return curve;
}

// A counted pointer field of the simulator takes `object` (the same object: nothing happens).
void Assign(WantRef &field, cIGZUnknown *object)
{
    auto *const old = static_cast<cIGZUnknown *>(field.object);
    if (object == old) return;
    if (object) object->AddRef();
    field.object = object;
    if (old) old->Release();
}

ifaces::GscObjectTable *ObjectTable() { return As<ifaces::GscObjectTable>(TSGlobals()->GetObjectTable()); }

// The object list of the object table (slot 31): a ring of {next, prev, object} with a head node.
struct ObjectNode {
    ObjectNode *next;
    ObjectNode *prev;
    void *object;
};

} // namespace wanttuning

using namespace wanttuning;

void cTSWantSimulatorTuningLoader::CollectSkillIds(std::set<int16_t> *skills)
{
    for (int16_t id : {int16_t(9), int16_t(10), int16_t(12), int16_t(11), int16_t(17), int16_t(18), int16_t(15)})
        skills->insert(skills->end(), id);
}

void cTSWantSimulatorTuningLoader::CollectCareerObjects(std::set<void *> *adult, std::set<void *> *teenElder,
                                                        std::set<void *> *major)
{
    ObjectNode *const head = *static_cast<ObjectNode **>(ObjectTable()->GetObjectList());
    for (ObjectNode *node = head->next; node != head; node = node->next) {
        void *const object = node->object;
        const int16_t kind = As<ifaces::cTSObject>(object)->GetAttribute(kKindQuery);
        if (kind == kAdultCareer) adult->insert(object);
        else if (kind == kTeenElderCareer) teenElder->insert(object);
        else if (kind == kMajorCareer) major->insert(object);
    }
}

std::set<std::string> &cTSWantSimulatorTuningLoader::UnknownStartTags()
{
    static std::set<std::string> tags;
    return tags;
}

std::set<std::string> &cTSWantSimulatorTuningLoader::UnknownEndTags()
{
    static std::set<std::string> tags;
    return tags;
}

bool cTSWantSimulatorTuningLoader::QueryInterface(uint32_t iid, void **out)
{
    if (iid != 1 && iid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSWantSimulatorTuningLoader::AddRef() { return uint32_t(++mRefCount); }

uint32_t cTSWantSimulatorTuningLoader::Release()
{
    if (mRefCount > 1) return uint32_t(--mRefCount);
    delete this;
    return 0;
}

bool cTSWantSimulatorTuningLoader::StartElement(const char *name, const char **attributes, uint32_t count, uint32_t)
{
    cTSWantSimulator *const owner = mOwner;
    if (Is(name, kWantSimulator)) {
        CollectSkillIds(&mSkills);
        CollectCareerObjects(&mAdultCareers, &mTeenElderCareers, &mMajorCareers);
        mHasCareers = !mAdultCareers.empty();
    } else if (Is(name, kInfluence)) {
    } else if (Is(name, kInfluenceTuning)) {
        // Every curve attribute: the influence curve from its points, and its inverse (each point's x and y swapped).
        for (uint32_t i = 0; i < count; i += 2) {
            if (!Is(attributes[i], kCurve)) continue;
            cITSPiecewiseFunction *const curve = NewCurve();
            curve->ParsePoints(attributes[i + 1]);
            cITSPiecewiseFunction *const inverse = NewCurve();
            for (int32_t p = 0; p < curve->GetPointCount(); ++p) {
                CurvePoint point;
                curve->GetPoint(&point, p);
                CurvePoint swapped{point.y, point.x};
                inverse->AddPoint(&swapped);
            }
            Assign(owner->mInfluenceCurve, curve);
            Assign(owner->mInverseInfluenceCurve, inverse);
            if (inverse) inverse->Release();
            if (curve) curve->Release();
        }
    } else if (Is(name, kLifetimeGoals)) {
        mMode = kModeLifetimeGoals;
    } else if (Is(name, kLifetimeWants)) {
        mMode = kModeLifetimeWants;
    } else if (Is(name, kAspiration)) {
        for (uint32_t i = 0; i < count; i += 2)
            if (Is(attributes[i], kName)) mAspiration = Map(kAspirations, attributes[i + 1], mAspiration);
    } else if (Is(name, kWant)) {
        if (mMode == kModeLifetimeGoals) {
            // A category want for the current aspiration per guid attribute.
            for (uint32_t i = 0; i < count; i += 2)
                if (Is(attributes[i], kGuid)) {
                    const uint32_t guid = hexparse::ParseHex32(attributes[i + 1]);
                    owner->AddCategoryWant(mAspiration, guid);
                }
        } else if (mMode == kModeLifetimeWants) {
            // A default want (any sim) of that guid, with the object and number as its parameter.
            uint32_t guid = 0, object = 0, number = 0;
            for (uint32_t i = 0; i < count; i += 2) {
                const char *const value = attributes[i + 1];
                if (Is(attributes[i], kGuid)) guid = hexparse::ParseHex32(value);
                else if (Is(attributes[i], kObject)) object = hexparse::ParseHex32(value);
                else if (Is(attributes[i], kNumber)) number = uint16_t(std::atoi(value));
            }
            if (!guid) return true;
            cITSWantDefinition *const definition = owner->GetWantDefinition(guid);
            if (!definition) return true;
            WantInstanceParam param;
            param.Construct();
            param.value = object;
            param.extra = int16_t(number);
            param.kind = definition->GetObjectType();
            cIGZUnknown *want = nullptr;
            if (void *block = cTSWantInstanceAdapters::Allocate(kWantInstanceSize))
                want = static_cast<cITSWantInstance *>(
                    cTSWantInstanceAdapters::ConstructParams(block, nullptr, kAnySim, guid, &param, nullptr, nullptr));
            if (want) want->AddRef();
            reinterpret_cast<ServiceRefVector *>(&owner->mDefaultWants)->PushBack(want);
            if (want) want->Release();
        }
    } else if (Is(name, kLevels)) {
    } else if (Is(name, kLevel)) {
        for (uint32_t i = 0; i < count; i += 2)
            if (Is(attributes[i], kName)) mLevelKey = int32_t(Map(kLevelNames, attributes[i + 1], uint32_t(mLevelKey)));
        owner->mLevelTables[mLevelKey].resize(kLevelCount, 0);
    } else if (Is(name, kThreshold)) {
        int32_t index = kUnset, score = kUnset;
        for (uint32_t i = 0; i < count; i += 2) {
            if (Is(attributes[i], kName)) index = int32_t(Map(kThresholds, attributes[i + 1], uint32_t(index)));
            else if (Is(attributes[i], kScore)) score = std::strtol(attributes[i + 1], nullptr, 0);
        }
        if (score < kLowestScore) score = kLowestScore;
        else if (score > kHighestScore) score = kHighestScore;
        std::vector<int32_t> &table = owner->mLevelTables[mLevelKey];
        // ORIGINAL-BUG: the index is only bounded above. A threshold without a known name keeps kUnset, whose byte offset
        // (index * 4) wraps to 0, so it overwrites the level's first entry; an empty table (no level element) is written
        // through its null begin.
        if (index < int32_t(kLevelCount))
            *reinterpret_cast<int32_t *>(reinterpret_cast<uintptr_t>(table.data()) + uint32_t(index) * 4u) = score;
    } else if (Is(name, kCategories)) {
    } else if (Is(name, kCategory)) {
        // The category's icons and string set (the string set defaults to the id).
        uint16_t id = 0, stringSet = 0;
        uint32_t primary = 0, secondary = 0;
        for (uint32_t i = 0; i < count; i += 2) {
            const char *const key = attributes[i], *const value = attributes[i + 1];
            if (Is(key, kId)) {
                id = uint16_t(std::strtol(value, nullptr, 0));
                if (!stringSet) stringSet = id;
            }
            if (Is(key, kPrimaryIcon)) primary = std::strtoul(value, nullptr, 0);
            if (Is(key, kSecondaryIcon)) secondary = std::strtoul(value, nullptr, 0);
            if (Is(key, kStringSet)) stringSet = uint16_t(std::strtol(value, nullptr, 0));
        }
        if (int16_t(id) > 0) {
            // The original stores the string set as a word into a dword (its high half is whatever its stack held);
            // GetWantText reads the low word only.
            WantInstancePair &entry = owner->mMap7c[int16_t(id)];
            entry.first = primary;
            entry.second = secondary;
            entry.third = stringSet;
        }
    } else if (Is(name, kSkills)) {
    } else if (Is(name, kSkill)) {
        // The tuning names this skill (its name attribute is read and not used).
        int16_t id = 0;
        for (uint32_t i = 0; i < count; i += 2)
            if (Is(attributes[i], kId)) id = int16_t(std::strtol(attributes[i + 1], nullptr, 0));
        mSkills.erase(id);
    } else if (Is(name, kBadges) || Is(name, kBadge) || Is(name, kCareers)) {
    } else if (Is(name, kCareer)) {
        // The tuning names this career (the type attribute says which set; the name is read and not used).
        bool adult = true, major = false;
        uint32_t guid = 0;
        for (uint32_t i = 0; i < count; i += 2) {
            const char *const key = attributes[i], *const value = attributes[i + 1];
            if (Is(key, kId)) {
                guid = std::strtoul(value, nullptr, 0);
            } else if (Is(key, kType)) {
                adult = Is(value, kAdult);
                major = Is(value, kMajor);
            }
        }
        if (mHasCareers) {
            void *const object = ObjectTable()->FindObjectWithGuid(guid);
            if (major) mMajorCareers.erase(object);
            else if (adult) mAdultCareers.erase(object);
            else mTeenElderCareers.erase(object);
        }
    } else if (Is(name, kPersonData)) {
    } else {
        UnknownStartTags().insert(name);
    }
    return true;
}

bool cTSWantSimulatorTuningLoader::EndElement(const char *name)
{
    if (Is(name, kWantSimulator)) {
        // Every skill and career the tuning did not name: its display name is looked up (and dropped), and each career's
        // definition is asked for its id and its name.
        for (int16_t skill : mSkills) {
            alignas(4) uint8_t bytes[sizeof(cRZString)];
            auto *const text = reinterpret_cast<cRZString *>(bytes);
            WantGetSkillDisplayName(text, skill);
            text->Destruct();
        }
        for (std::set<void *> *careers : {&mAdultCareers, &mTeenElderCareers, &mMajorCareers})
            for (void *object : *careers) {
                // Preserved: original calls GetObjectInfo twice per career (0x48e46c, 0x48e4ad) and ignores GetGUID.
                As<ifaces::cITSObjectSelector>(As<ifaces::cTSObject>(object)->GetObjectInfo())->GetGUID();
                cRZString text;
                As<ifaces::cITSObjectSelector>(As<ifaces::cTSObject>(object)->GetObjectInfo())->CopyCatalogName(&text);
            }
    } else if (Is(name, kInfluence) || Is(name, kInfluenceTuning)) {
    } else if (Is(name, kLifetimeGoals) || Is(name, kLifetimeWants)) {
        mMode = kModeNone;
    } else if (Is(name, kAspiration) || Is(name, kWant) || Is(name, kLevels)) {
    } else if (Is(name, kLevel)) {
        // The level's thresholds become strictly increasing.
        int32_t *const t = mOwner->mLevelTables[mLevelKey].data();
        for (uint32_t i = 0; i + 1 < kLevelCount; ++i)
            if (t[i] >= t[i + 1]) t[i + 1] = t[i] + 1;
    } else if (Is(name, kThreshold) || Is(name, kCategories) || Is(name, kCategory) || Is(name, kSkills) ||
               Is(name, kSkill) || Is(name, kBadges) || Is(name, kBadge) || Is(name, kCareers) || Is(name, kCareer) ||
               Is(name, kPersonData)) {
    } else {
        UnknownEndTags().insert(name);
    }
    return true;
}

void cTSWantSimulatorTuningLoader::LoadTuning(cTSWantSimulator *simulator)
{
    simulator->mCategoryWants.clear();
    reinterpret_cast<RefPtrVector *>(&simulator->mDefaultWants)->Clear();

    auto *const resources = As<ifaces::PersistResourceManager>(GetCachedPersistResourceManager());
    struct RecordKey {
        uint32_t words[4];
    } key{{0, kTuningType, kTuningGroup, 0}};
    void *record = nullptr;
    if (resources->OpenRecord(&key, &record, 0)) {
        void *stream = nullptr;
        if (static_cast<cIGZUnknown *>(record)->QueryInterface(kStreamIid, &stream)) {
            const uint32_t size = static_cast<uint32_t>(As<ifaces::cGZPersistDBSerialRecord>(stream)->GetSize());
            auto *const buffer = new uint8_t[size];
            As<ifaces::cGZPersistDBSerialRecord>(stream)->GetFieldVoid(buffer, size);
            auto *const read = static_cast<cIGZUnknown *>(stream);
            stream = nullptr;
            read->Release();

            cRZAutoRefCount<cIGZExpatXmlParser> parser;
            cIGZCOM *const framework = GZCOM();
            if (static_cast<uint8_t>(framework->GetClassObject(cGZExpatXmlParser::kClassId, cIGZExpatXmlParser::kIid,
                                                               parser.AsPPVoid()))) {
                auto *const loader = new cTSWantSimulatorTuningLoader;
                loader->AddRef();
                loader->mOwner = simulator;
                simulator->mCategoryWants.clear();
                simulator->mLevelTables.clear();
                simulator->mMap7c.clear();
                parser->SetContentHandler(loader);
                parser->Parse(reinterpret_cast<const char *>(buffer), size, true);
                loader->Release();
            }
            delete[] buffer;
        }
        As<ifaces::cGZPersistDBRecord>(record)->Close();
        if (stream) static_cast<cIGZUnknown *>(stream)->Release();
    } else {
        const std::vector<int32_t> thresholds(std::begin(kDefaultThresholds), std::end(kDefaultThresholds));
        for (int32_t level : kDefaultLevelKeys) simulator->mLevelTables[level] = thresholds;
    }
    if (record) static_cast<cIGZUnknown *>(record)->Release();
}

void __fastcall cTSWantSimulatorTuningLoaderAdapters::LoadTuning(cTSWantSimulator *simulator, void *)
{
    [[msvc::forceinline_calls]] cTSWantSimulatorTuningLoader::LoadTuning(simulator);
}
