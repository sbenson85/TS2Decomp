// cTSWantTreeLoader and cTSWantPropertySetLoader (lane IL): see the header. Element, attribute and value names are
// the XML's own tokens.
#include "ts/cTSWantTreeLoader.h"

#include "game/vtable.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cGZAny.h"
#include "gz/cGZExpatXmlParser.h" // the framework parser class (kClassId)
#include "gz/cGZPropertySet.h"
#include "rz/ServiceGetters.h" // GetCachedPersistResourceManager
#include "rz/StaticGetters.h"
#include "ts/cTSWantNode.h"
#include "ts/cTSWantTreeManager.h" // mTrees

#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <new>
#include "ifaces/cGZPersistDBSerialRecord.h"

static_assert(offsetof(cTSWantTreeLoader, mManager) == 0x04, "mManager");
static_assert(offsetof(cTSWantTreeLoader, mParser) == 0x08, "mParser");
static_assert(offsetof(cTSWantTreeLoader, mFactor) == 0x0c, "mFactor");
static_assert(offsetof(cTSWantTreeLoader, mSuperZero) == 0x14, "mSuperZero");
static_assert(offsetof(cTSWantTreeLoader, mBoolValue) == 0x1c, "mBoolValue");
static_assert(offsetof(cTSWantTreeLoader, mRangeIndex) == 0x28, "mRangeIndex");
static_assert(offsetof(cTSWantTreeLoader, mRefCount) == 0x2c, "mRefCount");
static_assert(offsetof(cTSWantTreeLoader, mTreeId) == 0x30, "mTreeId");
static_assert(offsetof(cTSWantTreeLoader, mInEditorValues) == 0x38, "mInEditorValues");
static_assert(offsetof(cTSWantTreeLoader, mSeenNode) == 0x39, "mSeenNode");
static_assert(offsetof(cTSWantTreeLoader, mPropertyLoader) == 0x3c, "mPropertyLoader");
static_assert(offsetof(cTSWantTreeLoader, mNode) == 0x44, "mNode");
static_assert(offsetof(cTSWantPropertySetLoader, mParser) == 0x5c, "cTSWantPropertySetLoader::mParser");
static_assert(offsetof(cTSWantPropertySetLoader, mTreeLoader) == 0x60, "cTSWantPropertySetLoader::mTreeLoader");

namespace {

// The XML names: element names, attribute names, attribute values.
constexpr const char *kTree = "tree";
constexpr const char *kWantNode = "wantNode";
constexpr const char *kPropertySet = "cGZPropertySetString";
constexpr const char *kEditorValues = "editorValues";
constexpr const char *kAds = "ads";
constexpr const char *kBool = "bool";
constexpr const char *kRange = "range";
constexpr const char *kChildren = "children";
constexpr const char *kComment = "comment";
constexpr const char *kVersion = "version";
constexpr const char *kKey = "key";
constexpr const char *kWeight = "weight";
constexpr const char *kSuperZero = "superZero";
constexpr const char *kValue = "value";
constexpr const char *kMin = "min";
constexpr const char *kMax = "max";
constexpr const char *kIndex = "index";
constexpr const char *kTrue = "True";
constexpr const char *kFalse = "False";
constexpr const char *kIdProperty = "id";

bool Is(const char *text, const char *name) { return std::strcmp(text, name) == 0; }

struct Mapping {
    const char *name;
    int32_t value;
};
// The <ads> key values: the advertisement factor.
constexpr Mapping kFactors[] = {
    {"age", 0},         {"aspiration", 1},      {"mood", 2},       {"personality", 3},
    {"relationship", 4}, {"aspirationScore", 5}, {"personData", 6},
};
// The <bool> key values, in the order the original tests them: life stages, aspirations, the trait poles.
constexpr Mapping kBoolKeys[] = {
    {"Baby", 0xd},          {"Toddler", 2},          {"Child", 1},           {"Teen", 3},
    {"Adult", 0},           {"Elder", 4},            {"Family", 2},          {"Romance", 1},
    {"Wealth", 4},          {"Fortune", 4},          {"Knowledge", 0x20},    {"Reputation", 0x10},
    {"Popularity", 0x10},   {"GrowUp", 0x40},        {"PleasureSeeker", 0x80}, {"GrilledCheese", 0x100},
    {"None", 0},            {"Mean", 2},             {"Nice", 1},            {"Sloppy", 0xc},
    {"Neat", 0xb},          {"Shy", 0xa},            {"Outgoing", 9},        {"Lazy", 4},
    {"Active", 3},          {"Serious", 8},          {"Playful", 7},
};

// The value of the first mapping whose name is `text`; `previous` when none is.
template <size_t N> int32_t Map(const Mapping (&map)[N], const char *text, int32_t previous)
{
    for (const Mapping &m : map)
        if (Is(text, m.name)) return m.value;
    return previous;
}

constexpr int32_t kNewestVersion = 8; // versions above it and below kOldestVersion are noted once (nothing else)
constexpr int32_t kOldestVersion = 3;
constexpr uint32_t kStreamIid = 0xc56b8f08;

// A counted pointer field takes `object` (the same object: nothing happens).
template <class T, class U> void Assign(T *&field, U *object)
{
    T *const typed = object;
    T *const old = field;
    if (typed == old) return;
    if (typed) typed->AddRef();
    field = typed;
    if (old) old->Release();
}
// A counted pointer field is cleared, then its object released.
template <class T> void Drop(T *&field)
{
    if (T *const old = field) {
        field = nullptr;
        old->Release();
    }
}

// The nodes are ours (ts/cTSWantNode.h): the loader writes the fields the original writes directly and calls the slots.
cTSWantNode *Fields(cITSWantNode *node) { return static_cast<cTSWantNode *>(node); }

} // namespace

bool cTSWantTreeLoader::sNewVersionSeen = false;
bool cTSWantTreeLoader::sOldVersionSeen = false;

std::map<std::string, uint32_t> &cTSWantTreeLoader::UnknownStartTags()
{
    static std::map<std::string, uint32_t> tags;
    return tags;
}

std::map<std::string, uint32_t> &cTSWantTreeLoader::UnknownEndTags()
{
    static std::map<std::string, uint32_t> tags;
    return tags;
}

bool cTSWantTreeLoader::QueryInterface(uint32_t iid, void **out)
{
    if (iid != 1 && iid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSWantTreeLoader::AddRef() { return uint32_t(++mRefCount); }

uint32_t cTSWantTreeLoader::Release()
{
    if (mRefCount > 1) return uint32_t(--mRefCount);
    // The members' releases, last declared first (the fields are not cleared).
    if (mNode) mNode->Release();
    if (mProperties) mProperties->Release();
    if (mPropertyLoader) mPropertyLoader->Release();
    if (mParser) mParser->Release();
    delete this;
    return 0;
}

void cTSWantTreeLoader::Reset()
{
    Drop(mParser);
    mManager = nullptr;
    Drop(mPropertyLoader);
    Drop(mProperties);
    Drop(mNode);
}

bool cTSWantTreeLoader::StartElement(const char *name, const char **attributes, uint32_t count, uint32_t a4)
{
    if (mInEditorValues) return true;
    if (Is(name, kEditorValues)) {
        mInEditorValues = true;
        return true;
    }
    if (Is(name, kComment)) return true;
    if (Is(name, kTree)) {
        mVersion = 0;
        for (uint32_t i = 0; i < count; i += 2)
            if (Is(attributes[i], kVersion)) mVersion = std::strtol(attributes[i + 1], nullptr, 0);
        if (mVersion > kNewestVersion) sNewVersionSeen = true;
        else if (mVersion < kOldestVersion) sOldVersionSeen = true;
        return true;
    }
    if (Is(name, kChildren)) return true;
    if (Is(name, kWantNode)) {
        mSeenNode = true;
        cITSWantNode *const node = new cTSWantNode;
        node->AddRef();
        if (mNode) {
            mNode->AddChild(node);
        } else {
            // A tree's root: kept under the tree id unless the manager already has a tree of that id (then dropped).
            WantTreeRefMap &trees = mManager->mTrees;
            if (trees.find(mTreeId) != trees.end()) {
                node->Release();
                return true;
            }
            trees[mTreeId] = node;
        }
        node->SetParent(mNode);
        Assign(mNode, node);
        node->Release();
        return true;
    }
    if (Is(name, kPropertySet)) {
        // A property set reader takes over until its end tag (it hands that back: cTSWantPropertySetLoader::EndElement).
        Assign(mPropertyLoader, new cTSWantPropertySetLoader);
        Assign(mProperties, new cGZPropertySetString);
        auto *const loader = static_cast<cTSWantPropertySetLoader *>(mPropertyLoader);
        loader->mTarget = static_cast<cGZPropertySetString *>(mProperties);
        Assign(loader->mParser, mParser);
        loader->mTreeLoader = this;
        cIGZExpatContentHandler *const face = loader;
        mParser->PushHandlers(name);
        mParser->SetContentHandler(face);
        face->StartElement(name, attributes, count, a4);
        return true;
    }
    if (Is(name, kAds)) {
        mFactor = kNoFactor;
        mWeight = 0;
        mSuperZero = false;
        mBoolKey = 0;
        mBoolValue = false;
        mRangeMax = 0;
        mRangeMin = 0;
        mRangeIndex = 0;
        for (uint32_t i = 0; i < count; i += 2) {
            const char *const attribute = attributes[i];
            const char *const value = attributes[i + 1];
            if (Is(attribute, kKey)) {
                mFactor = uint32_t(Map(kFactors, value, int32_t(mFactor)));
            } else if (Is(attribute, kWeight)) {
                mWeight = std::strtol(value, nullptr, 0);
            } else if (Is(attribute, kSuperZero)) {
                if (Is(value, kTrue)) mSuperZero = true;
                else if (Is(value, kFalse)) mSuperZero = false;
            }
        }
        if (mFactor != kNoFactor && mNode) {
            Fields(mNode)->mWeights[mFactor] = mWeight;
            Fields(mNode)->mSuperZero[mFactor] = mSuperZero;
        }
        return true;
    }
    if (Is(name, kBool)) {
        for (uint32_t i = 0; i < count; i += 2) {
            const char *const attribute = attributes[i];
            const char *const value = attributes[i + 1];
            if (Is(attribute, kValue)) {
                if (Is(value, kTrue)) mBoolValue = true;
                else if (Is(value, kFalse)) mBoolValue = false;
            }
            if (Is(attribute, kKey)) mBoolKey = Map(kBoolKeys, value, mBoolKey);
        }
        return true;
    }
    if (Is(name, kRange)) {
        for (uint32_t i = 0; i < count; i += 2) {
            const char *const attribute = attributes[i];
            const char *const value = attributes[i + 1];
            if (Is(attribute, kMin)) mRangeMin = std::strtol(value, nullptr, 0);
            else if (Is(attribute, kMax)) mRangeMax = std::strtol(value, nullptr, 0);
            else if (Is(attribute, kIndex)) mRangeIndex = std::strtol(value, nullptr, 0);
        }
        return true;
    }
    UnknownStartTags()[name] = mTreeId;
    return true;
}

bool cTSWantTreeLoader::EndElement(const char *name)
{
    if (Is(name, kEditorValues)) {
        mInEditorValues = false;
    } else if (mInEditorValues) {
        return true;
    } else if (Is(name, kComment) || Is(name, kChildren) || Is(name, kAds)) {
    } else if (Is(name, kTree)) {
        mSeenNode = false;
    } else if (Is(name, kWantNode)) {
        if (mNode) Assign(mNode, mNode->GetParent());
    } else if (Is(name, kPropertySet)) {
        if (mNode) {
            mNode->SetId(mTreeId);
            if (mProperties) mNode->SetProperties(mProperties);
            if (!mNode->GetDefinition()) {
                // The node is dropped: from its parent, or (a root) from the manager's trees if it is the tree there.
                if (cITSWantNode *const parent = mNode->GetParent()) {
                    parent->RemoveChild(mNode);
                } else {
                    WantTreeRefMap &trees = mManager->mTrees;
                    const auto it = trees.find(mTreeId);
                    if (it != trees.end() && it->second.Get() == mNode) trees.erase(it); // releases it
                }
                mNode->Detach();
                Drop(mNode);
            }
        } else if (!mSeenNode && mProperties) {
            // The tree's own property set: its id.
            const GZServiceString key(kIdProperty);
            gz::AnyUint32 id(0);
            if (mProperties->GetPropertyValue(&key, &id)) mTreeId = id.mValue;
        }
    } else if (Is(name, kBool)) {
        if (mNode) {
            switch (mFactor) {
            case 0: Fields(mNode)->mAgeFlags[mBoolKey] = mBoolValue; break;
            case 1: Fields(mNode)->mAspirationFlags[mBoolKey] = mBoolValue; break;
            case 3: Fields(mNode)->mPersonalityFlags[mBoolKey] = mBoolValue; break;
            default: break;
            }
        }
    } else if (Is(name, kRange)) {
        if (mNode) {
            cTSWantNode *const node = Fields(mNode);
            switch (mFactor) {
            case 2: node->mMoodRange[0] = mRangeMin, node->mMoodRange[1] = mRangeMax; break;
            case 4: node->mRelationshipRange[0] = mRangeMin, node->mRelationshipRange[1] = mRangeMax; break;
            case 5: node->mAspirationScoreRange[0] = mRangeMin, node->mAspirationScoreRange[1] = mRangeMax; break;
            case 6:
                node->mPersonDataRange[0] = mRangeMin, node->mPersonDataRange[1] = mRangeMax;
                node->mPersonDataIndex = mRangeIndex;
                break;
            default: break;
            }
        }
    } else {
        UnknownEndTags()[name] = mTreeId;
    }
    // Any end tag ends a property set read.
    Drop(mPropertyLoader);
    Drop(mProperties);
    return true;
}

void cTSWantTreeLoader::LoadTree(const void *key, void *manager)
{
    auto *const resources = static_cast<cIGZPersistResourceManager *>(GetCachedPersistResourceManager());
    cIGZPersistDBRecord *record = nullptr;
    if (resources->OpenRecord(*static_cast<const cGZPersistResourceKey *>(key), &record, 0)) {
        cIGZUnknown *stream = nullptr;
        void *face = nullptr;
        const bool answered = record->QueryInterface(kStreamIid, &face);
        stream = static_cast<cIGZUnknown *>(face);
        if (answered) {
            const uint32_t size = static_cast<uint32_t>(As<ifaces::cGZPersistDBSerialRecord>(stream)->GetSize());
            auto *const buffer = new uint8_t[size];
            As<ifaces::cGZPersistDBSerialRecord>(stream)->GetFieldVoid(buffer, size);
            Drop(stream);

            cRZAutoRefCount<cIGZExpatXmlParser> parser; // released at the end of the block, after the buffer
            cIGZCOM *const framework = GZCOM();
            if (static_cast<uint8_t>(framework->GetClassObject(cGZExpatXmlParser::kClassId, cIGZExpatXmlParser::kIid,
                                                               parser.AsPPVoid()))) {
                auto *const loader = new cTSWantTreeLoader;
                loader->AddRef();
                loader->mManager = static_cast<cTSWantTreeManager *>(manager);
                Assign(loader->mParser, parser.Get());
                parser->SetContentHandler(loader);
                parser->Parse(reinterpret_cast<const char *>(buffer), size, true);
                loader->Reset();
                loader->Release();
            }
            delete[] buffer;
        }
        record->Close();
        if (stream) stream->Release();
    }
    if (record) record->Release();
}

cTSWantPropertySetLoader::~cTSWantPropertySetLoader() { Drop(mParser); }

bool cTSWantPropertySetLoader::EndElement(const char *name)
{
    const bool result = cGZPropertySetSerializerXmlString::EndElement(name);
    if (Is(name, kPropertySet)) {
        mParser->PopHandlers();
        mTreeLoader->EndElement(name);
    }
    return result;
}

cTSWantTreeLoader *__fastcall cTSWantTreeLoaderAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSWantTreeLoader;
}

void __fastcall cTSWantTreeLoaderAdapters::Reset(Self *self, void *) { self->Reset(); }

uint32_t __fastcall cTSWantTreeLoaderAdapters::Release(Self *self, void *) { return self->cTSWantTreeLoader::Release(); }

bool __fastcall cTSWantTreeLoaderAdapters::StartElement(Self *self, void *, const char *name, const char **attributes,
                                                        uint32_t count, uint32_t a4)
{
    return self->cTSWantTreeLoader::StartElement(name, attributes, count, a4);
}

bool __fastcall cTSWantTreeLoaderAdapters::EndElement(Self *self, void *, const char *name)
{
    return self->cTSWantTreeLoader::EndElement(name);
}
