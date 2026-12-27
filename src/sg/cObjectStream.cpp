// nTSSG::cObject's stream helpers and ReadFromStream (lane 261126t). See sg/cObjectStream.h.
#include "gz/cIGZUnknown.h"
#include "sg/cObjectStream.h"

#include "compgeom/VecStream.h" // ReadVec3, ReadRotation
#include "game/game.h"
#include "game/vtable.h"
#include "gz/cFloatEvents.h"
#include "gz/cGZEventReflector.h" // AsAttributeValue
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZPersistDBRecord.h"
#include "ifaces/cIGZCOM.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "ifaces/cIGZPersistResourceManager.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cTSObject.h"
#include "misc/SmallVirtuals.h" // cBranchNodesMaskBitAndIIDFilter
#include "rz/ServiceGetters.h"  // CachedServiceGetter
#include "rz/StaticGetters.h"   // GZCOM
#include "rz/StringKeyParser.h"
#include "rz/cRZIniFile.h" // cRZIniStringHelpers::SplitOff
#include "sg/SGLocalString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cFindAttributeNodesTraversal.h"
#include "sg/cFindBonesTraversal.h"
#include "sg/cObject.h"
#include "sg/cSceneGraphSystem.h" // cISceneNodeIterator
#include "sg/cSkinExtension.h"
#include "sg/cTextureManager.h" // ResolveResourceName
#include "ts/cITSPersistDBRecord.h"
#include "world/cSerializableMap.h"

#include <cstring>
#include <new>
#include <vector>

namespace nTSSG {

namespace {

// A cRZString local SplitOff builds on raw memory, destroyed at the end of the scope.
struct RawString {
    union {
        cRZString s;
    };
    RawString() {}
    RawString(const RawString &) = delete;
    RawString &operator=(const RawString &) = delete;
    ~RawString() { s.mString.~basic_string(); }
};

constexpr uint32_t kStreamMagic = 0xfa1c39f7;  // the record's first word (the object kind)
constexpr uint32_t kFirstVersion = 0xc;        // versions 0xc-0x11 are read
constexpr uint32_t kVersionCount = 6;
constexpr uint32_t kObjectSkin = 0xc;          // the skin extension kind an object's own skins have
constexpr int32_t kSkipFlags = 0xf;            // what FindNodeByName / LoadObjectModel / the traversal skip
constexpr uint32_t kMaterialType = 0x49596978; // a material definition's resource type
constexpr const char *kMaterialSuffix = "_txmt";
constexpr uint32_t kRecordIid = 0x3b2271c0;    // the stream's persist record (its group, when the owner has none)
constexpr uint32_t kTraversalClass = 0x9d054f52; // the attribute traversal's class (iid cIFindAttributeNodesTraversal)
constexpr uint32_t kMorphChannel = 0x69c7eb40; // the morph weights' attribute id

constexpr uint32_t kStreamVersion = 0x11;           // the version written (the newest ReadFromStream reads)
constexpr const char *kStreamHeader = "cObject";    // the header text (read and not used)
constexpr uint32_t kBonesClass = 0x5ca10ca7;        // the bone traversal's class (nGZSceneGraph::cFindBonesTraversal)

// A node's morph attributes as its slot 5 names them: the channel, then the morph.
struct MorphName {
    const char *mChannel;
    const char *mMorph;
};

// The iterator a node's slot 51 range holds: slot 5 fills `out` with the attribute's two names and returns it.
class cIMorphAttributeIterator : public cIGZUnknown {
public:
    virtual cIMorphAttributeIterator *Clone() = 0;                    // 3
    virtual bool IsEqual(const cIMorphAttributeIterator *other) = 0;  // 4
    virtual const MorphName *Get(MorphName *out) = 0;                 // 5
    virtual void Next() = 0;                                          // 6
};

// A counted iterator range (a cursor and the two ends) as the node slots 44 / 51 return it, let go of end first.
template <class Iterator> struct CountedRange {
    Iterator *mCurrent = nullptr;
    Iterator *mBegin = nullptr;
    Iterator *mEnd = nullptr;
    CountedRange() = default;
    CountedRange(const CountedRange &) = delete;
    CountedRange &operator=(const CountedRange &) = delete;
    ~CountedRange()
    {
        if (mEnd) mEnd->Release();
        if (mBegin) mBegin->Release();
        if (mCurrent) mCurrent->Release();
    }
    bool AtEnd() { return mCurrent->IsEqual(mEnd); }
};

// One morph weight as WriteToStream collects them (0x44 bytes, the game's std::vector element): the channel, the
// morph, the weight. Copies get the game's cRZString vtable and a zero count, as the element's copy (0x256c30) does.
struct MorphRecord {
    cRZString mChannel;
    cRZString mMorph;
    float mWeight;
    MorphRecord(const char *channel, const char *morph, float weight) : mWeight(weight)
    {
        Init(mChannel, channel);
        Init(mMorph, morph);
    }
    MorphRecord(const MorphRecord &other) : mWeight(other.mWeight)
    {
        Init(mChannel, other.mChannel.mString);
        Init(mMorph, other.mMorph.mString);
    }
    MorphRecord &operator=(const MorphRecord &other)
    {
        mChannel.mString = other.mChannel.mString;
        mMorph.mString = other.mMorph.mString;
        mWeight = other.mWeight;
        return *this;
    }
    ~MorphRecord()
    {
        mChannel.mString.~basic_string();
        mMorph.mString.~basic_string();
    }

private:
    static void Init(cRZString &s, const std::string &text) { ::new (&s) cRZString(text); }
};
static_assert(sizeof(MorphRecord) == 0x44, "the game's element size");

ifaces::cITSPersistSystem *PersistSystem()
{
    return As<ifaces::cITSPersistSystem>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
}

// `key` parsed as a material definition's resource key into `result`; true when the resource manager has it.
bool MaterialExists(StringKeyParser::Result *result, const cRZString &key)
{
    StringKeyParser::ParseKey(result, key.mString.c_str(), kMaterialType, nullptr);
    void *const manager = PersistSystem()->GetResourceManager();
    // The parsed key's four words are the resource key (type, group, instance, resource).
    const ::cGZPersistResourceKey resourceKey{result->value, result->id, result->hash24, result->crc32};
    return As<ifaces::cIGZPersistResourceManager>(manager)->TestForKey(&resourceKey) != 0;
}

// ---- ReadFromStream (0x25dd70) ----

// The object a stream is read into, with the stream and the version read from its header.
class ObjectReader {
public:
    ObjectReader(cObjectMembers *object, ifaces::cIGZIStream *stream) : mObject(object), mStream(stream) {}

    uint8_t Read();

private:
    uint32_t MaterialGroup();
    bool ResolveMaterial(SGLocalString &name, const char *material);
    void ReadMaterial(nGZSceneGraph::cISkinExtension *skin);
    void ReadSkin(int32_t index);
    void ReadModel();
    void ReadNodeTransforms();
    void SetMorphWeight(nGZSceneGraph::cICompositionTreeNode *node, const char *channel, const char *morph,
                        float weight);
    void ReadMorphWeights(uint32_t count);

    cObjectMembers *mObject;
    ifaces::cIGZIStream *mStream;
    uint32_t mVersion = 0;
};

// The resource group to look a material up in: the owner's (its slot 50), else the stream's record's (its persist
// record's key group); 0 when neither answers.
uint32_t ObjectReader::MaterialGroup()
{
    uint32_t group = 0;
    if (mObject->mOwner && mObject->mOwner->GetLightingOverride(&group)) return group;
    void *raw = nullptr;
    if (mStream->QueryInterface(kRecordIid, &raw)) {
        const ::cGZPersistResourceKey &key = static_cast< ::cITSPersistDBRecord *>(raw)->GetPersistDBRecord()->GetKey();
        group = key.group;
    }
    if (raw) static_cast<cIGZUnknown *>(raw)->Release();
    return group;
}

// A '#' material name: true when its definition exists as named; else, when there is a group, `name` resolved from
// `material` in that group, then in no group, until one exists.
bool ObjectReader::ResolveMaterial(SGLocalString &name, const char *material)
{
    StringKeyParser::Result result{};
    RawString key;
    {
        const std::string text = name.value.mString + kMaterialSuffix;
        cObjectStreamAdapters::ConstructRZStringFromStd(&key.s, nullptr, &text);
    }
    if (MaterialExists(&result, key.s)) return true;
    const uint32_t group = MaterialGroup();
    if (!group) return false;
    nGZSceneGraph::ResolveResourceName(name.value.AsInterface(), material, group, nullptr);
    key.s.mString = name.value.mString + kMaterialSuffix;
    if (MaterialExists(&result, key.s)) return true;
    nGZSceneGraph::ResolveResourceName(name.value.AsInterface(), material, 0, nullptr);
    key.s.mString = name.value.mString + kMaterialSuffix;
    return MaterialExists(&result, key.s);
}

// One material attribute: its name and subset. A name "<material>-cutout-<cutout>" records the subset's cutout; the
// material is applied to the subset of `skin` unless it is a '#' name that does not resolve. Nothing without a skin.
void ObjectReader::ReadMaterial(nGZSceneGraph::cISkinExtension *skin)
{
    SGLocalString attribute;
    mStream->GetGZStr(&attribute.value);
    SGLocalString subsetName;
    mStream->GetGZStr(&subsetName.value);
    if (!skin) return;
    const char *material = attribute.Text();
    const char *const subset = subsetName.Text();
    SGLocalString head;
    SGLocalString cutout;
    if (SplitCutoutName(attribute.Text(), &head.value, &cutout.value)) {
        nTSWorld::cMapString key;
        key.mString = subset;
        mObject->mCutouts[key].mString = cutout.value.mString;
        material = head.Text();
    }
    SGLocalString name(material);
    const std::string &text = name.value.mString;
    if (text.empty() || text[0] != '#' || ResolveMaterial(name, material))
        mObject->Face()->ApplySkinMaterial(skin, name.Text(), subset, 0);
}

// One skin: its name, kind (from version 0x11) and material attributes. Version 0xd's first skin is the model itself
// (loaded, then its first skin found); otherwise the model's own skins and other kinds are found by name, the rest
// loaded as object models.
void ObjectReader::ReadSkin(int32_t index)
{
    SGLocalString name;
    mStream->GetGZStr(&name.value);
    uint32_t kind = kObjectSkin;
    if (mVersion > 0x10) mStream->GetUint32(&kind);
    nGZSceneGraph::cISkinExtension *skin;
    if (mVersion == 0xd && index == 0) {
        mObject->Face()->LoadModel(name.value.mString.empty() ? nullptr : name.Text(), 1);
        skin = nGZSceneGraph::FindSkinExtension(mObject->Face(), kObjectSkin, nullptr);
    } else {
        // the model name (the cRZString at +0x9c, its slot 5: the text at +0xa0)
        if (_stricmp(name.Text(), mObject->mName.mString.c_str()) == 0 || kind != kObjectSkin)
            skin = nGZSceneGraph::FindSkinExtensionByName(mObject->Face(), name.Text(), nullptr);
        else
            skin = nGZSceneGraph::LoadObjectModel(mObject->Face(), name.Text(), nullptr, 0, kSkipFlags);
    }
    int32_t count = 0; // uninitialised in the original: a silent stream reads no materials
    mStream->GetSint32(&count);
    for (int32_t i = 0; i < count; ++i) ReadMaterial(skin);
}

// The model: before version 0xd its name (loaded) and an unused word; from 0xd the object's skins undone. From 0xe
// the model's name loaded again (null: the owner's), the owner's when that fails.
void ObjectReader::ReadModel()
{
    if (mVersion < 0xd) {
        SGLocalString name;
        mStream->GetGZStr(&name.value);
        mObject->Face()->LoadModel(name.Text(), 1);
        int32_t unused = 0;
        mStream->GetSint32(&unused);
    } else {
        for (nGZSceneGraph::cISkinExtension *skin = nGZSceneGraph::FindSkinExtension(mObject->Face(), kObjectSkin, nullptr);
             skin; skin = nGZSceneGraph::FindSkinExtension(mObject->Face(), kObjectSkin, nullptr))
            nGZSceneGraph::UndoSkin(skin);
    }
    if (mVersion > 0xd) {
        SGLocalString name;
        mStream->GetGZStr(&name.value);
        if (!mObject->Face()->LoadModel(name.value.mString.empty() ? nullptr : name.Text(), 1))
            mObject->Face()->LoadModel(nullptr, 1);
    }
}

// The named transform nodes' transforms (before version 0xf each with an unused float).
void ObjectReader::ReadNodeTransforms()
{
    uint32_t count = 0; // uninitialised in the original: a silent stream reads no transforms
    mStream->GetUint32(&count);
    for (uint32_t i = 0; i < count; ++i) {
        SGLocalString name;
        mStream->GetGZStr(&name.value);
        nGZCompGeom::Vec3 position;
        math::Quaternion rotation;
        nGZCompGeom::ReadRotation(nGZCompGeom::ReadVec3(mStream, &position), &rotation);
        if (mVersion < 0xf) {
            float unused = 0.0f;
            mStream->GetFloat32(&unused);
        }
        const nGZSceneGraph::cRigidTransform transform{
            {position.x, position.y, position.z, rotation.x, rotation.y, rotation.z, rotation.w}};
        if (nGZSceneGraph::cITransformNode *const node =
                nGZSceneGraph::FindNodeByName(name.Text(), mObject->Face(), kSkipFlags))
            node->SetTransform(&transform);
    }
}

// `weight` sent (slot 7, as a cFloatEvent) to each of `node`'s morph attributes named `channel` / `morph`.
void ObjectReader::SetMorphWeight(nGZSceneGraph::cICompositionTreeNode *node, const char *channel, const char *morph,
                                  float weight)
{
    CountedRange<cIMorphAttributeIterator> range;
    node->MakeIterator51(&range, kMorphChannel);
    uint32_t index = 0;
    while (!range.AtEnd()) {
        MorphName names;
        if (_stricmp(morph, range.mCurrent->Get(&names)->mMorph) == 0 &&
            _stricmp(channel, range.mCurrent->Get(&names)->mChannel) == 0) {
            const nGZEvent::cFloatEvent event(weight);
            node->SetAttribute(kMorphChannel, index, nGZEvent::AsAttributeValue(&event));
        }
        range.mCurrent->Next();
        ++index;
    }
}

// `count` morph weights (channel, morph, weight), each set on every node of the object's tree that has morphs (a
// traversal object from the framework, class 0x9d054f52).
void ObjectReader::ReadMorphWeights(uint32_t count)
{
    void *raw = nullptr;
    GZCOM()->GetClassObject(kTraversalClass, nGZSceneGraph::cIFindAttributeNodesTraversal::kIid, &raw);
    auto *const traversal = static_cast<nGZSceneGraph::cIFindAttributeNodesTraversal *>(raw);
    // ORIGINAL-BUG: the traversal is not checked before it is used (0x25dd70); the framework always makes one.
    traversal->SetFilter(kSkipFlags);
    traversal->SetAttributeId(kMorphChannel);
    traversal->Traverse(mObject->Face());
    const uint32_t nodes = traversal->Count();
    SGLocalString channel;
    SGLocalString morph;
    for (uint32_t i = 0; i < count; ++i) {
        mStream->GetGZStr(&channel.value);
        mStream->GetGZStr(&morph.value);
        float weight = 0.0f; // uninitialised in the original
        mStream->GetFloat32(&weight);
        for (uint32_t j = 0; j < nodes; ++j) SetMorphWeight(traversal->At(j), channel.Text(), morph.Text(), weight);
    }
    traversal->Release();
}

uint8_t ObjectReader::Read()
{
    nGZSceneGraph::GetNodeTag(mObject->Face());
    uint32_t magic = 0; // stream locals start at 0 (uninitialised in the original): a silent stream fails the magic
    mStream->GetUint32(&magic);
    mStream->GetUint32(&mVersion);
    SGLocalString header; // read and not used
    mStream->GetGZStr(&header.value);
    if (magic != kStreamMagic || mVersion - kFirstVersion >= kVersionCount) return 0;

    ReadModel();
    int32_t skins = 0;
    mStream->GetSint32(&skins);
    for (int32_t i = 0; i < skins; ++i) ReadSkin(i);
    if (mVersion > 0xe) {
        nGZCompGeom::Vec3 position;
        math::Quaternion rotation;
        nGZCompGeom::ReadRotation(nGZCompGeom::ReadVec3(mStream, &position), &rotation);
        mObject->Face()->SetTranslation(&position.x);
        mObject->Face()->SetRotation(&rotation.x);
    }
    ReadNodeTransforms();
    if (mVersion < 0x10) return 1;
    uint32_t morphs = 0;
    mStream->GetUint32(&morphs);
    if (morphs) ReadMorphWeights(morphs);
    return 1;
}

// ---- WriteToStream (0x264930) ----

// The object written to a stream.
class ObjectWriter {
public:
    ObjectWriter(cObjectMembers *object, ifaces::cIGZOStream *stream) : mObject(object), mStream(stream) {}

    uint8_t Write();

private:
    void WriteSkins();
    void WriteTransform(const nGZSceneGraph::cRigidTransform &position, const nGZSceneGraph::cRigidTransform &rotation);
    void WriteNodeTransforms(nGZSceneGraph::cIFindBonesTraversal *bones);
    void CollectMorphWeights(std::vector<MorphRecord> &records);

    cObjectMembers *mObject;
    ifaces::cIGZOStream *mStream;
};

// Each skin of the object's own: its name, word, and name map (count, then each name and its key).
void ObjectWriter::WriteSkins()
{
    int32_t count = 0;
    for (nGZSceneGraph::cISkinExtension *skin = nGZSceneGraph::NextSkinExtension(mObject->Face(), nullptr); skin;
         skin = nGZSceneGraph::NextSkinExtension(mObject->Face(), skin))
        ++count;
    mStream->SetSint32(count);
    for (nGZSceneGraph::cISkinExtension *skin = nGZSceneGraph::NextSkinExtension(mObject->Face(), nullptr); skin;
         skin = nGZSceneGraph::NextSkinExtension(mObject->Face(), skin)) {
        SGLocalString name(skin->GetName());
        mStream->SetGZStr(&name.value);
        mStream->SetUint32(skin->GetWord());
        const int32_t mapped = skin->GetNameMapCount();
        mStream->SetSint32(mapped);
        for (int32_t i = 0; i < mapped; ++i) {
            mStream->SetRZCharStr(skin->GetMappedName(i));
            mStream->SetRZCharStr(skin->GetMappedKey(i));
        }
    }
}

// A translation (from `position`) and a rotation (from `rotation`), as the stream stores a placement.
void ObjectWriter::WriteTransform(const nGZSceneGraph::cRigidTransform &position,
                                  const nGZSceneGraph::cRigidTransform &rotation)
{
    const float *const t = position.Translation();
    const float *const r = rotation.Rotation();
    const nGZCompGeom::Vec3 translation{t[0], t[1], t[2]};
    math::Quaternion orientation;
    orientation.x = r[0];
    orientation.y = r[1];
    orientation.z = r[2];
    orientation.w = r[3];
    nGZCompGeom::WriteRotation(nGZCompGeom::WriteVec3(mStream, &translation), &orientation);
}

// The bones `bones` (a bone traversal from the framework) finds in the object's tree, skipping the flagged nodes
// like the read side, by tag, each with its transform.
void ObjectWriter::WriteNodeTransforms(nGZSceneGraph::cIFindBonesTraversal *bones)
{
    bones->SetFilter(kSkipFlags);
    bones->SetCollectUntagged(false);
    bones->Traverse(mObject->Face());
    const uint32_t count = bones->Count();
    mStream->SetUint32(count);
    for (uint32_t i = 0; i < count; ++i) {
        nGZSceneGraph::cICompositionTreeNode *const node = bones->At(i);
        SGLocalString tag(nGZSceneGraph::GetNodeTag(node));
        mStream->SetGZStr(&tag.value);
        const nGZSceneGraph::cRigidTransform rotation = node->GetLocalTransform(); // asked twice, rotation first
        const nGZSceneGraph::cRigidTransform position = node->GetLocalTransform();
        WriteTransform(position, rotation);
    }
}

// The morph weights of every node of the object's tree that is a composition node without the skip flags: each
// distinct (channel, morph) pair once, case-insensitively, the first node's weight kept.
void ObjectWriter::CollectMorphWeights(std::vector<MorphRecord> &records)
{
    nRZSceneGraph::cBranchNodesMaskBitAndIIDFilter filter = nRZSceneGraph::cBranchNodesMaskBitAndIIDFilter(
        kSkipFlags, nGZSceneGraph::cICompositionTreeNode::kIid);
    // ORIGINAL-BUG: the event's value is never set before the node's slot 10 is asked; a node that does not answer
    // leaves the weight the last answer gave (in the original, whatever the stack held before the first). The event
    // here starts at zero (the one divergence: no reachable node leaves the value unset, the morph attribute always
    // answers).
    nGZEvent::cFloatEvent event;
    {
        CountedRange<nGZSceneGraph::cISceneNodeIterator> nodes;
        mObject->Face()->MakeIterator44(&nodes, 0, &filter);
        while (!nodes.AtEnd()) {
            nGZSceneGraph::cICompositionTreeNode *const node = nodes.mCurrent->Get();
            { // the node's morph cursors are released before the node cursor moves on
                CountedRange<cIMorphAttributeIterator> morphs;
                node->MakeIterator51(&morphs, kMorphChannel);
                for (uint32_t index = 0; !morphs.AtEnd(); ++index) {
                    MorphName names;
                    SGLocalString channel(morphs.mCurrent->Get(&names)->mChannel);
                    SGLocalString morph(morphs.mCurrent->Get(&names)->mMorph);
                    // (The node cursor is asked again for each morph, as in the original.)
                    nodes.mCurrent->Get()->GetAttribute(nGZEvent::AsAttributeValue(&event), kMorphChannel, index);
                    bool known = false;
                    for (const MorphRecord &record : records) {
                        if (_stricmp(morph.Text(), record.mMorph.mString.c_str()) == 0 &&
                            _stricmp(channel.Text(), record.mChannel.mString.c_str()) == 0) {
                            known = true;
                            break;
                        }
                    }
                    if (!known) records.push_back(MorphRecord(channel.Text(), morph.Text(), event.mValue));
                    morphs.mCurrent->Next();
                }
            }
            nodes.mCurrent->Next();
        }
    }
}

uint8_t ObjectWriter::Write()
{
    nGZSceneGraph::GetNodeTag(mObject->Face()); // asked and not used
    mStream->SetUint32(kStreamMagic);
    mStream->SetUint32(kStreamVersion);
    SGLocalString header(kStreamHeader);
    mStream->SetGZStr(&header.value);
    mStream->SetGZStr(&mObject->mName); // the model name (the cRZString at +0x9c)
    WriteSkins();
    // The object's own transform, asked twice: the translation from the first answer, the rotation from the second.
    const nGZSceneGraph::cRigidTransform position = mObject->Face()->GetLocalTransform();
    const nGZSceneGraph::cRigidTransform rotation = mObject->Face()->GetLocalTransform();
    WriteTransform(position, rotation);
    void *raw = nullptr; // let go of last
    GZCOM()->GetClassObject(kBonesClass, nGZSceneGraph::cIFindBonesTraversal::kIid, &raw);
    auto *const bones = static_cast<nGZSceneGraph::cIFindBonesTraversal *>(raw);
    // ORIGINAL-BUG: the traversal is not checked before it is used (0x264930).
    WriteNodeTransforms(bones);
    std::vector<MorphRecord> records;
    CollectMorphWeights(records);
    mStream->SetUint32(uint32_t(records.size()));
    for (MorphRecord &record : records) {
        mStream->SetGZStr(&record.mChannel);
        mStream->SetGZStr(&record.mMorph);
        mStream->SetFloat32(record.mWeight);
    }
    records.clear();
    bones->Release();
    return 1;
}

} // namespace

cRZString *__fastcall cObjectStreamAdapters::ConstructRZStringFromStd(cRZString *out, void *, const std::string *text)
{
    return ::new (out) cRZString(*text);
}

bool __cdecl SplitCutoutName(const char *text, cRZString *head, cRZString *rest)
{
    rest->AsInterface()->FromChar(text);
    cRZString before;
    rzini::SplitOff(*rest, "-cutout-", before);
    head->mString = before.mString;
    return head->AsInterface()->Strlen() != 0;
}

uint8_t __fastcall cObjectStreamAdapters::ReadFromStream(cObjectMembers *self, void *, ifaces::cIGZIStream *stream)
{
    return ObjectReader(self, stream).Read();
}

uint8_t __fastcall cObjectStreamAdapters::WriteToStream(cObjectMembers *self, void *, ifaces::cIGZOStream *stream)
{
    return ObjectWriter(self, stream).Write();
}

} // namespace nTSSG
