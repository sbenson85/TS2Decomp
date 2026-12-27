#pragma once
// golden_cas_sg: the scene graph's resources. Each is built through its own interface, written by the engine's writer
// into memory as it is in a package, and read back into a new object by the engine's reader.
#include "cas_sg/engine.h"
#include "world/mesh_container.h"
#include "world/scenegraph_suite.h" // the memory streams, ReadResource and the mesh container's classes

#include "gz/cIGZPersistDBSegment.h"
#include "sg/cBoneDataExtension.h"
#include "sg/cDataListExtension.h"
#include "sg/cDataListItem.h"
#include "sg/cGeometryNode.h"
#include "sg/cImageData.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cResourceNode.h"
#include "sg/cShape.h"
#include "sg/cTagExtension.h"
#include "sg/cTransformNode.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace golden::resources {

using namespace nGZSceneGraph;

// A counted object of the engine's, let go at the end of the scope.
template <class T> class Ref {
public:
    explicit Ref(T *object) : mObject(object) { mObject->AddRef(); }
    ~Ref() { mObject->Release(); }
    Ref(const Ref &) = delete;
    Ref &operator=(const Ref &) = delete;
    T *operator->() const { return mObject; }
    T *Get() const { return mObject; }

private:
    T *const mObject;
};

std::string OrNone(const char *text) { return text ? text : "(none)"; }

// ---- streams ----

Bytes Write(cISGResource *resource)
{
    MemoryOut stream;
    stream.AddRef(); // locals: balanced counting must not delete them
    cGZPersistBinaryWriter writer;
    writer.mRefCount = 1;
    writer.WriteRoot(resource, &stream, nullptr);
    return stream.mBytes;
}

uint32_t WordAt(const Bytes &bytes, size_t index)
{
    uint32_t word = 0;
    if (bytes.size() >= (index + 1) * 4) std::memcpy(&word, bytes.data() + index * 4, 4);
    return word;
}

// Writes `from`, reads the bytes into `to`, and compares what every resource has: the stream's head, its length, the
// name, and that the one read writes the same bytes again.
void RoundTrip(Test &t, cISGResource *from, cISGResource *to, uint32_t classId, uint32_t objects = 1)
{
    const Bytes bytes = Write(from);
    t.Equal("stream: version", Word(WordAt(bytes, 0)), "0xffff0001");
    t.Equal("stream: other resources", WordAt(bytes, 1), 0u);
    t.Equal("stream: objects", WordAt(bytes, 2), objects);
    t.Equal("stream: the first object's class", Word(WordAt(bytes, 3)), Word(classId));
    t.Equal("stream: read to its end", ReadResource(bytes, to), true);
    t.Equal("name", OrNone(to->GetName()), OrNone(from->GetName()));
    // Nodes are read as they are added, each in front of its siblings, so reading turns their order round.
    const Bytes again = Write(to);
    if (classId != cResourceNode::kClassId) {
        t.True("written again: the same bytes", again == bytes);
        return;
    }
    t.Equal("written again: as many bytes", again.size(), bytes.size());
    const Ref second(cResourceNode::Create());
    t.Equal("read again", ReadResource(again, second->GetResource()), true);
    t.True("written a third time: the first bytes", Write(second->GetResource()) == bytes);
}

// ---- materials (TXMT) ----

void Material(Test &t)
{
    const Ref built(cMaterialDefinition::Create()), read(cMaterialDefinition::Create());
    built->GetResource()->AssignAndSubmit("golden_brick_txmt", nullptr);
    built->SetMaterialName("golden_brick");
    built->SetMaterialType("StandardMaterial");
    built->SetProperty("stdMatDiffCoef", "0.8,0.7,0.6");
    built->SetProperty("stdMatAlphaBlendMode", "none");
    built->SetProperty("stdMatBaseTextureName", "brick-red");
    built->SetProperty("stdMatAlphaBlendMode", "blend"); // set again: changed, not added
    built->AddTextureByName("brick-red");
    built->AddTextureByName("brick-bump");

    RoundTrip(t, built->GetResource(), read->GetResource(), cMaterialDefinition::kClassId);
    t.Equal("material name", OrNone(read->GetMaterialName()), "golden_brick");
    t.Equal("material type", OrNone(read->GetMaterialType()), "StandardMaterial");
    std::string properties;
    for (uint32_t i = 0; i < read->CountProperties(); ++i) {
        MaterialPropertyText text;
        read->GetProperty(&text, i);
        properties += std::string(text.mName) + "=" + text.mValue + ";";
    }
    t.Equal("properties, by name", properties,
            "stdMatAlphaBlendMode=blend;stdMatBaseTextureName=brick-red;stdMatDiffCoef=0.8,0.7,0.6;");
    t.Equal("a property", OrNone(read->FindProperty("stdMatDiffCoef")), "0.8,0.7,0.6");
    t.Equal("its name in another case", OrNone(read->FindProperty("STDMATDIFFCOEF")), "(none)");
    t.Equal("found all the same when asked to", OrNone(read->FindPropertyNoCase("STDMATDIFFCOEF")), "0.8,0.7,0.6");
    if (t.Equal("textures", read->CountTextures(), 2u)) {
        t.Equal("texture 0, by name", OrNone(read->GetTextureName(0)), "brick-bump");
        t.Equal("texture 1, by name", OrNone(read->GetTextureName(1)), "brick-red");
    }
    t.True("equal to the one written", read->IsEqual(built.Get()));
    const Ref copy(read->Clone());
    t.True("a copy is equal", copy->IsEqual(built.Get()));
    copy->SetProperty("stdMatDiffCoef", "1,1,1");
    t.Equal("until it is changed", copy->IsEqual(built.Get()), false);
    t.Equal("which the first does not see", OrNone(read->FindProperty("stdMatDiffCoef")), "0.8,0.7,0.6");

    // A texture given by its number is held; one given or read by its name is not, until it is drawn.
    Textures &textures = Engine::Get().GetFramework().Graph().GetTextures();
    t.Equal("held by those that have the name", textures.References("brick-red"), 0);
    copy->AddTextureById(textures.FindOrLoad("brick-red"));
    t.Equal("no texture more", copy->CountTextures(), 2u);
    t.Equal("held by the one that has the number", textures.References("brick-red"), 1);
    {
        const Ref second(copy->Clone());
        t.Equal("and by its copy", textures.References("brick-red"), 2);
    }
    t.Equal("until the copy is gone", textures.References("brick-red"), 1);
    copy->AddTextureByName("brick-red");
    t.Equal("or the name is given again", textures.References("brick-red"), 0);
}

void MaterialVectors(Test &t)
{
    const Ref material(cMaterialDefinition::Create());
    for (const auto &[name, value] : {std::pair{"offsetX", "1"}, {"offsetY", "2"}, {"offsetZ", "3"}, {"scaleX", "0.5"},
                                      {"scaleY", "0.25"}, {"tone", "warm"}, {"width", "4"}})
        material->SetProperty(name, value);
    t.Equal("no value differs", material->MergeVectorProperties(), true);
    t.Equal("properties left", material->CountProperties(), 4u);
    t.Equal("three joined", OrNone(material->FindProperty("offset")), "1,2,3");
    t.Equal("two joined", OrNone(material->FindProperty("scale")), "0.5,0.25");
    t.Equal("the parts are gone", OrNone(material->FindProperty("offsetY")), "(none)");
    t.Equal("the others stay", OrNone(material->FindProperty("tone")), "warm");
    material->SetProperty("scaleX", "8");
    material->SetProperty("scaleY", "9");
    t.Equal("parts that differ from the vector that is there", material->MergeVectorProperties(), false);
    t.Equal("change nothing", OrNone(material->FindProperty("scale")), "0.5,0.25");
}

// ---- textures (TXTR) ----

enum ImageFormat : int32_t { kRgba32 = 1, kRgb24 = 2, kGrey8 = 3, kDxt1 = 4, kDxt3 = 5, kDxt5 = 8 };

Bytes LevelBytesOf(cIImageData &image, uint32_t level)
{
    const uint8_t *const data = image.LevelData(level);
    return Bytes(data, data + image.LevelBytes(level));
}
// Every byte of every level another than its neighbours'.
void FillLevels(cIImageData &image)
{
    for (uint32_t level = 0; level < image.LevelCount(); ++level) {
        uint8_t *const data = image.LevelData(level);
        for (uint32_t i = 0; i < image.LevelBytes(level); ++i) data[i] = static_cast<uint8_t>(i * 7 + level * 31 + 1);
    }
}

void Texture(Test &t)
{
    struct Format {
        const char *name;
        ImageFormat format;
        std::array<uint32_t, 5> bytes; // of the levels 16 x 8, 8 x 4, 4 x 2, 2 x 1 and 1 x 1
    };
    static constexpr Format kFormats[] = {
        {"32 bits", kRgba32, {512, 128, 32, 8, 4}}, {"24 bits", kRgb24, {384, 96, 24, 6, 3}},
        {"grey", kGrey8, {128, 32, 8, 2, 1}},       {"DXT1", kDxt1, {64, 16, 8, 8, 8}},
        {"DXT3", kDxt3, {128, 32, 16, 16, 16}},     {"DXT5", kDxt5, {128, 32, 16, 16, 16}},
    };
    static constexpr std::array<std::array<int32_t, 2>, 5> kSizes = {{{16, 8}, {8, 4}, {4, 2}, {2, 1}, {1, 1}}};
    for (const Format &format : kFormats) {
        const std::string what = format.name;
        const Ref built(cImageData::Create()), read(cImageData::Create());
        built->GetResource()->AssignAndSubmit("golden_wall_txtr", nullptr);
        built->Init(16, 8, 5, format.format, 2.0f, 1);
        built->SetName("golden_wall");
        built->SetEntryScale(0.5f);
        const float colour[4] = {1.0f, 0.0f, 0.2f, 1.0f};
        built->SetEntryColour(colour);
        FillLevels(*built.Get());

        RoundTrip(t, built->GetResource(), read->GetResource(), cImageData::kClassId);
        t.Equal(what + ": format", read->GetFormat(), format.format);
        t.Equal(what + ": scale", read->GetScale(), 2.0f);
        t.Equal(what + ": entries", read->EntryCount(), 1);
        t.Equal(what + ": entry scale", read->GetEntryScale(), 0.5f);
        t.Equal(what + ": image name", OrNone(read->GetNameText()), "golden_wall");
        float back[4] = {};
        read->GetEntryColour(back);
        for (int i = 0; i < 4; ++i)
            t.True(what + ": entry colour " + std::to_string(i), std::abs(back[i] - colour[i]) < 0.5f / 255);
        if (!t.Equal(what + ": levels", read->LevelCount(), 5u)) continue;
        uint32_t total = 0;
        for (uint32_t level = 0; level < 5; ++level) {
            const std::string at = what + ": level " + std::to_string(level);
            t.Equal(at + ": width", read->LevelWidth(level), kSizes[level][0]);
            t.Equal(at + ": height", read->LevelHeight(level), kSizes[level][1]);
            t.Equal(at + ": size", read->LevelBytes(level), format.bytes[level]);
            t.True(at + ": bytes", LevelBytesOf(*read.Get(), level) == LevelBytesOf(*built.Get(), level));
            total += format.bytes[level];
        }
        t.Equal(what + ": all levels", read->TotalBytes(), total);
    }
}

void TexturePixels(Test &t)
{
    const Ref image(cImageData::Create());
    image->Init(4, 4, 1, kRgba32, 1.0f, 1);
    const float black[4] = {1, 0, 0, 0}, mixed[4] = {0.5f, 1.0f, 0.25f, 0.0f}; // alpha, red, green, blue
    image->Fill(black, 0);
    image->SetPixel(2, 1, mixed, 0);
    uint32_t words[16];
    std::memcpy(words, image->LevelData(0), sizeof words);
    t.Equal("a filled pixel", Word(words[0]), "0xff000000");
    t.Equal("the pixel set", Word(words[1 * 4 + 2]), "0x80ff4000");
    t.Equal("its neighbour", Word(words[1 * 4 + 3]), "0xff000000");
    float back[4] = {};
    image->GetPixel(back, 2, 1, 0);
    t.True("read back: alpha", std::abs(back[0] - 0x80 / 255.0f) < 1e-6f);
    t.True("read back: red", std::abs(back[1] - 1.0f) < 1e-6f);
    t.True("read back: green", std::abs(back[2] - 0x40 / 255.0f) < 1e-6f);
    t.Equal("read back: blue", back[3], 0.0f);
}

// The setting for small video memory: a large image is read without its top levels, a small one whole.
void TextureReduction(Test &t)
{
    const Ref big(cImageData::Create()), little(cImageData::Create()), readLarge(cImageData::Create()),
        readSmall(cImageData::Create()), ignoring(cImageData::Create());
    big->Init(64, 32, 4, kDxt1, 1.0f, 1); // 2048 pixels; the limit is 1024
    little->Init(32, 32, 4, kDxt1, 1.0f, 1);
    FillLevels(*big.Get());
    FillLevels(*little.Get());
    const Bytes largeBytes = Write(big->GetResource()), smallBytes = Write(little->GetResource());
    Engine &engine = Engine::Get();
    engine.SetSetting("imageDataSizeReductionOnLoad", 1);
    t.Equal("the large one is read", ReadResource(largeBytes, readLarge->GetResource()), true);
    t.Equal("the small one is read", ReadResource(smallBytes, readSmall->GetResource()), true);
    engine.SetSwitch("ignoreImageDataSizeReductionOnLoad", true);
    ReadResource(largeBytes, ignoring->GetResource());
    engine.SetSwitch("ignoreImageDataSizeReductionOnLoad", false);
    engine.SetSetting("imageDataSizeReductionOnLoad", 0);

    t.Equal("large: levels", readLarge->LevelCount(), 3u);
    t.Equal("large: width", readLarge->LevelWidth(0), 32);
    t.Equal("large: height", readLarge->LevelHeight(0), 16);
    t.True("large: the first level is the second written",
           LevelBytesOf(*readLarge.Get(), 0) == LevelBytesOf(*big.Get(), 1));
    t.True("large: the last is the last", LevelBytesOf(*readLarge.Get(), 2) == LevelBytesOf(*big.Get(), 3));
    t.Equal("small: levels", readSmall->LevelCount(), 4u);
    t.Equal("small: width", readSmall->LevelWidth(0), 32);
    t.Equal("the setting ignored: width", ignoring->LevelWidth(0), 64);

    big->DropTopLevels(2);
    t.Equal("levels dropped by hand", big->LevelCount(), 2u);
    t.Equal("what is the first level then", big->LevelWidth(0), 16);
}

// ---- nodes (CRES) ----

template <class Interface> Interface *NewExtension(cIObjectGraphNode *node, cIGZUnknown *made)
{
    const Ref held(made);
    cIExtension *extension = nullptr;
    Interface *face = nullptr;
    made->QueryInterface(cIExtension::kIid, reinterpret_cast<void **>(&extension));
    node->AddExtension(extension); // which keeps it
    made->QueryInterface(Interface::kIid, reinterpret_cast<void **>(&face));
    extension->Release();
    static_cast<cIExtension *>(face)->Release();
    return face;
}
template <class Interface> Interface *FindExtension(cIObjectGraphNode *node)
{
    Interface *face = nullptr;
    if (!node->FindExtension(Interface::kIid, reinterpret_cast<void **>(&face), nullptr) || !face) return nullptr;
    static_cast<cIExtension *>(face)->Release();
    return face;
}

cTransformNode *NewJoint(cICompositionTreeNode *parent, const char *tag, std::array<float, 3> translation,
                         std::array<float, 4> rotation)
{
    cTransformNode *const joint = cTransformNode::Create();
    joint->SetTag(tag);
    joint->SetTransformParts(translation.data(), rotation.data());
    parent->AddChild(joint);
    return joint;
}

// The tree in one line: "tag(child child(...))".
std::string Tree(cICompositionTreeNode *node)
{
    std::string text = OrNone(node->GetTag()), children;
    for (cICompositionTreeNode *child = node->GetFirstChild(); child; child = child->GetNextSibling())
        children += (children.empty() ? "" : " ") + Tree(child);
    return children.empty() ? text : text + "(" + children + ")";
}
cICompositionTreeNode *FindTag(cICompositionTreeNode *node, const std::string &tag)
{
    if (OrNone(node->GetTag()) == tag) return node;
    for (cICompositionTreeNode *child = node->GetFirstChild(); child; child = child->GetNextSibling())
        if (cICompositionTreeNode *const found = FindTag(child, tag)) return found;
    return nullptr;
}

constexpr float kHalfRoot = 0.70710677f; // of 2: a quarter turn's quaternion

void NodeTree(Test &t)
{
    const Ref built(cResourceNode::Create()), read(cResourceNode::Create());
    built->GetResource()->AssignAndSubmit("golden_skeleton_cres", nullptr);
    built->SetTag("root");
    built->UnidentifiedSlot63(3); // the skin kind
    cTransformNode *const hip = NewJoint(built.Get(), "hip", {1, 2, 3}, {0, 0, kHalfRoot, kHalfRoot});
    NewJoint(built.Get(), "prop", {-4, 0, 0.5f}, {0, 0, 0, 1});
    cTransformNode *const knee = NewJoint(hip, "knee", {1, 0, 0}, {0, 0, 0, 1});
    knee->SetLimit(5);
    NewJoint(knee, "foot", {0, 2, 0}, {kHalfRoot, 0, 0, kHalfRoot});
    // A child is added in front of the others.
    t.Equal("the tree built", Tree(built.Get()), "root(prop hip(knee(foot)))");

    RoundTrip(t, built->GetResource(), read->GetResource(), cResourceNode::kClassId, 5);
    t.Equal("the tree read, brothers turned round", Tree(read.Get()), "root(hip(knee(foot)) prop)");
    t.Equal("the skin kind", read->UnidentifiedSlot64(), 3u);
    cICompositionTreeNode *const foot = FindTag(read.Get(), "foot");
    if (!t.True("the foot is there", foot != nullptr)) return;
    t.Equal("its parent", OrNone(foot->GetParent()->GetTag()), "knee");
    t.Equal("the knee's limit", foot->GetParent()->GetLimit55(), 5u);
    t.Equal("the foot has none", foot->GetLimit55(), 0x7fffffffu);
    const cRigidTransform local = foot->GetLocalTransform();
    const std::array<float, 7> wantedLocal = {0, 2, 0, kHalfRoot, 0, 0, kHalfRoot};
    for (int i = 0; i < 7; ++i)
        t.Equal("the foot's own transform, " + std::to_string(i), local.mValues[i], wantedLocal[i]);

    // The hip turns a quarter about z: the knee's x is the root's y, and the foot's y its -x.
    const auto near3 = [&](const std::string &what, const cRigidTransform &transform, std::array<float, 3> wanted) {
        for (int i = 0; i < 3; ++i)
            t.True(what + ", " + "xyz"[i] + " is " + std::to_string(transform.mValues[i]),
                   std::abs(transform.mValues[i] - wanted[i]) < 1e-5f);
    };
    near3("the knee in the root's space", foot->GetParent()->GetWorldTransform(), {1, 3, 3});
    near3("the foot in the root's space", foot->GetWorldTransform(), {-1, 3, 3});
}

void NodeExtensions(Test &t)
{
    const Ref built(cResourceNode::Create()), read(cResourceNode::Create());
    built->GetResource()->AssignAndSubmit("golden_lamp_cres", nullptr);
    cTransformNode *const joint = NewJoint(built.Get(), "bulb", {0, 0, 1}, {0, 0, 0, 1});

    const float two[2] = {0.25f, -8.0f}, three[3] = {1.5f, 2.5f, 3.5f}, four[4] = {0, kHalfRoot, 0, kHalfRoot};
    const uint8_t bytes[] = {0x00, 0xff, 0x7f, 0x10, 0x20};
    auto *const list = NewExtension<cIDataListExtension>(built.Get(), cDataListExtension::Create());
    list->SetListName("lamp");
    list->SetBool("lit", true);
    list->SetSint32("watts", -60);
    list->SetFloat32("reach", 4.75f);
    list->SetVector2("patch", two);
    list->SetVector3("place", three);
    list->SetQuaternion("turn", four);
    list->SetString("colour", "warm white");
    list->SetByteArray("raw", bytes, sizeof bytes);
    list->MakeList("shades");
    cIDataListItem *shades = nullptr;
    if (t.True("the inner list", list->GetList("shades", &shades) && shades)) {
        const Ref shade(static_cast<cIDataListItem *>(new cDataListItem));
        shade->SetName("a shade with a long name");
        shade->SetSint32(12);
        shades->AddItem(shade.Get());
        shades->Release();
    }
    auto *const bone = NewExtension<cIBoneDataExtension>(joint, cBoneDataExtension::Create());
    t.Equal("a bone's first axes", bone->GetAxisH() * 100 + bone->GetAxisM() * 10 + bone->GetAxisS(), 301);
    bone->SetAxisH(1);
    bone->SetAxisM(2);
    bone->SetAxisS(5);
    bone->SetScale(1.25f);
    bone->SetQuaternion(four);
    NewExtension<cITagExtension>(joint, cTagExtension::Create())->SetTagText("switch");

    // The two nodes, their three extensions; the list's items are part of it.
    RoundTrip(t, built->GetResource(), read->GetResource(), cResourceNode::kClassId, 5);

    auto *const readList = FindExtension<cIDataListExtension>(read.Get());
    if (t.True("the list is there", readList != nullptr)) {
        bool lit = false;
        int32_t watts = 0;
        float reach = 0, patch[2] = {}, place[3] = {}, turn[4] = {};
        cRZString colour;
        const void *raw = nullptr;
        uint32_t rawSize = 0;
        t.Equal("list name", OrNone(readList->GetListName()), "lamp");
        t.Equal("items", readList->GetCount(), 9u);
        t.True("lit", readList->GetBool("lit", &lit) && lit);
        t.True("watts", readList->GetSint32("watts", &watts));
        t.Equal("watts: value", watts, -60);
        t.True("reach", readList->GetFloat32("reach", &reach));
        t.Equal("reach: value", reach, 4.75f);
        t.True("patch", readList->GetVector2("patch", patch) && std::equal(patch, patch + 2, two));
        t.True("place", readList->GetVector3("place", place) && std::equal(place, place + 3, three));
        t.True("turn", readList->GetQuaternion("turn", turn) && std::equal(turn, turn + 4, four));
        t.True("colour", readList->GetString("colour", &colour));
        t.Equal("colour: value", std::string(colour.ToChar()), "warm white");
        t.True("raw", readList->GetByteArray("raw", &raw, &rawSize));
        t.True("raw: bytes", rawSize == sizeof bytes && std::memcmp(raw, bytes, sizeof bytes) == 0);
        t.Equal("an item that is not there", readList->GetSint32("volts", &watts), false);
        t.Equal("the type of one", readList->GetType("place"), uint32_t(cIDataListItem::kVector3));
        cIDataListItem *inner = nullptr;
        if (t.True("shades", readList->GetList("shades", &inner) && inner)) {
            t.Equal("shades: items", inner->GetCount(), 1u);
            t.Equal("shades: name", OrNone(inner->GetItem(0)->GetName()), "a shade with a long name");
            t.Equal("shades: value", inner->GetItem(0)->GetSint32(), 12);
            inner->Release();
        }
    }
    cICompositionTreeNode *const bulb = FindTag(read.Get(), "bulb");
    if (!t.True("the bulb is there", bulb != nullptr)) return;
    auto *const readBone = FindExtension<cIBoneDataExtension>(bulb);
    if (t.True("the bone data is there", readBone != nullptr)) {
        t.Equal("axes", readBone->GetAxisH() * 100 + readBone->GetAxisM() * 10 + readBone->GetAxisS(), 125);
        t.Equal("bone scale", readBone->GetScale(), 1.25f);
        t.True("bone rotation", std::equal(four, four + 4, readBone->GetQuaternion()));
    }
    auto *const tag = FindExtension<cITagExtension>(bulb);
    if (t.True("the tag is there", tag != nullptr)) t.Equal("tag text", OrNone(tag->GetTagText()), "switch");
}

// ---- shapes (SHPE) ----

void Shape(Test &t)
{
    Materials &materials = Engine::Get().GetFramework().Graph().GetMaterials();
    {
        const Ref built(cShape::Create()), read(cShape::Create());
        built->GetResource()->AssignAndSubmit("golden_chair_shpe", nullptr);
        const int32_t levels[] = {0, 2, 4};
        built->SetLods(3, levels);
        built->BindMaterial("golden_wood", "frame");
        built->BindMaterial("golden_cloth", "seat");
        built->BindMaterial("golden_leather", "seat"); // instead of the cloth
        built->AddRenderGroup("golden_first", "frame");
        built->AddRenderGroup("golden_second", "frame");
        built->SetSubsetWord(77, "seat");

        const Bytes bytes = Write(built->GetResource());
        t.Equal("stream: the class", Word(WordAt(bytes, 3)), Word(cShape::kClassId));
        t.Equal("stream: read to its end", ReadResource(bytes, read->GetResource()), true);
        t.True("written again: the same bytes", Write(read->GetResource()) == bytes);
        t.Equal("name", OrNone(read->GetResource()->GetName()), "golden_chair_shpe");
        t.Equal("the frame's material", OrNone(read->MaterialNameOf("frame")), "golden_wood");
        t.Equal("the seat's", OrNone(read->MaterialNameOf("seat")), "golden_leather");
        t.Equal("nothing else's", OrNone(read->MaterialNameOf("back")), "(none)");
        const auto &shape = *static_cast<const cShape *>(read.Get());
        t.True("levels of detail",
               std::equal(shape.mLods.begin(), shape.mLods.end(), std::begin(levels), std::end(levels)));
        std::string bindings;
        for (const auto &[subset, binding] : shape.mBindings)
            bindings += std::string(subset.cell.GetText()) + ":" + Word(binding.mMask) + ":" +
                        std::to_string(binding.mWord) + " ";
        t.True("the frame's two groups", bindings.find("frame:0x00000003:0 ") != std::string::npos);
        t.True("the seat's word", bindings.find("seat:0x00000000:77 ") != std::string::npos);
        t.Equal("the wood is held by both", materials.References("golden_wood"), 2);
        t.Equal("the cloth by neither", materials.References("golden_cloth"), 0);

        // A shape without levels of its own is shown at every distance.
        const Ref plain(cShape::Create()), readPlain(cShape::Create());
        ReadResource(Write(plain->GetResource()), readPlain->GetResource());
        const auto &plainShape = *static_cast<const cShape *>(readPlain.Get());
        t.Equal("without levels: how many are read", plainShape.mLods.size(), 1u);
        t.Equal("without levels: which", plainShape.mLods.empty() ? 0 : plainShape.mLods[0], cShape::kDefaultLod);
    }
    t.Equal("the shapes gone, the wood is let go", materials.References("golden_wood"), 0);

    // A subset in every group is written with all 32 names, so all must be known. They stay so: no test after this one
    // can have a group of its own.
    for (int i = 0; i < 32; ++i) RenderGroupRegistry()->BitOfName(("golden_group_" + std::to_string(i)).c_str());
    const Ref everywhere(cShape::Create()), readEverywhere(cShape::Create());
    everywhere->BindMaterial("golden_wood", "frame");
    everywhere->SetRenderGroupMask(0xffffffffu, "frame");
    ReadResource(Write(everywhere->GetResource()), readEverywhere->GetResource());
    const auto &shape = *static_cast<const cShape *>(readEverywhere.Get());
    if (t.Equal("one subset", shape.mBindings.size(), 1u))
        t.Equal("in every group", Word(shape.mBindings.begin()->second.mMask), "0xffffffff");
}

// ---- geometry nodes (GMND) ----

// The package the resources are in. Those a written resource names are saved to it: it notes the keys and takes none.
class Package final : public cIGZPersistDBSegment {
public:
    uint32_t mRefCount = 1;
    std::vector<uint32_t> mSavedTypes;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override { return --mRefCount; }
    bool TestForRecord(const cGZPersistResourceKey &) override { return false; }
    bool CreateNewRecord(const cGZPersistResourceKey &key, cIGZPersistDBRecord **) override
    {
        mSavedTypes.push_back(key.type);
        return false;
    }

    bool Init() override { lotworld::Unexpected("Init"); }
    bool Shutdown() override { lotworld::Unexpected("Shutdown"); }
    uint8_t Open(bool, bool) override { lotworld::Unexpected("Open"); }
    bool AutoOpen(bool, bool) override { lotworld::Unexpected("AutoOpen"); }
    bool IsOpen() const override { lotworld::Unexpected("IsOpen"); }
    bool IsWritable() const override { lotworld::Unexpected("IsWritable"); }
    uint8_t Close() override { lotworld::Unexpected("Close"); }
    uint8_t Flush() override { lotworld::Unexpected("Flush"); }
    void GetPath(cIGZString &) override { lotworld::Unexpected("GetPath"); }
    bool SetPath(const cIGZString &) override { lotworld::Unexpected("SetPath"); }
    bool Lock() override { lotworld::Unexpected("Lock"); }
    bool Unlock() override { lotworld::Unexpected("Unlock"); }
    uint32_t GetSegmentID() const override { lotworld::Unexpected("GetSegmentID"); }
    bool SetSegmentID(const uint32_t *) override { lotworld::Unexpected("SetSegmentID"); }
    void SetSegmentCache(cIGZUnknown *) override { lotworld::Unexpected("SetSegmentCache"); }
    uint32_t GetRecordCount(cIGZPersistResourceKeyFilter *) override { lotworld::Unexpected("GetRecordCount"); }
    uint32_t GetResourceKeyList(cIGZPersistResourceKeyList *, cIGZPersistResourceKeyFilter *) override
    {
        lotworld::Unexpected("GetResourceKeyList");
    }
    uint32_t GetRecordSize(const cGZPersistResourceKey &) override { lotworld::Unexpected("GetRecordSize"); }
    bool OpenRecord(const cGZPersistResourceKey &, cIGZPersistDBRecord **, uint32_t) override
    {
        lotworld::Unexpected("OpenRecord");
    }
    bool CloseRecord(cIGZPersistDBRecord *) override { lotworld::Unexpected("CloseRecord"); }
    bool AbortRecord(cIGZPersistDBRecord *) override { lotworld::Unexpected("AbortRecord"); }
    bool DeleteRecord(const cGZPersistResourceKey &) override { lotworld::Unexpected("DeleteRecord"); }
    uint32_t ReadRecord(const cGZPersistResourceKey &, void *, uint32_t *) override
    {
        lotworld::Unexpected("ReadRecord");
    }
    bool WriteRecord(const cGZPersistResourceKey &, const void *, uint32_t) override
    {
        lotworld::Unexpected("WriteRecord");
    }
    uint32_t GetSegmentChangeID() override { lotworld::Unexpected("GetSegmentChangeID"); }
    bool GetRecordChangeID(const cGZPersistResourceKey &, uint32_t *) override
    {
        lotworld::Unexpected("GetRecordChangeID");
    }
    void SetNamespace(cIGZUnknown *) override { lotworld::Unexpected("SetNamespace"); }
    bool GetNamespace(cIGZUnknown **) override { lotworld::Unexpected("GetNamespace"); }
};

void GeometryNode(Test &t)
{
    Package package;
    cGZPersistResourceManager &resources = Engine::Get().GetFramework().Resources();
    MeshContainer &mesh = NewContainer();
    static constexpr float kCorners[3][3] = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0.5f}};
    constexpr uint32_t kPositions = 0x5b830781, kFloat3 = 2;
    mesh.AddLinkage();
    const uint32_t positions = mesh.AddElement(kPositions, 0, kFloat3, 0);
    mesh.SetElementData(positions, 3, kCorners, sizeof kCorners, nullptr, 0);
    mesh.AddLinkageElement(0, static_cast<uint16_t>(positions));
    mesh.SetLinkageReferencedSize(0, 3);
    static constexpr uint16_t kTriangle[] = {2, 0, 1};
    mesh.AddGroup(2, "leaf", 0, 7);
    mesh.SetGroupVertexIndices(0, kTriangle, 3);
    const cGeometryTransform bone{{1, 2, 3}, {0, 0, 0, 1}};
    mesh.AddTransform(&bone);
    mesh.AddNamePair("morph", "leaf");
    const std::string summary = gmdcsum::Summarize(mesh).Line();
    {
        const Ref built(cGeometryNode::Create()), read(cGeometryNode::Create());
        static_cast<cISGResource *>(built.Get())->AssignAndSubmit("golden_leaf_gmnd", &package);
        built->SetContainer(&mesh);
        const Bytes bytes = Write(static_cast<cISGResource *>(built.Get()));
        // The mesh is another resource, named after the node: its key is in the stream's head.
        t.Equal("the mesh's name", OrNone(static_cast<cISGResource &>(mesh).GetName()), "golden_leaf_gmdc");
        cGZPersistResourceKey key{};
        static_cast<cISGResource &>(mesh).CopyKeyTo(&key);
        t.Equal("the mesh's type", Word(key.type), "0xac4f8687");
        if (t.Equal("saved with the node", package.mSavedTypes.size(), 1u))
            t.Equal("which is the mesh", Word(package.mSavedTypes[0]), Word(key.type));
        t.True("the mesh is known by its key", resources.IsResourceCached(key) != 0);
        t.Equal("stream: other resources", WordAt(bytes, 1), 1u);
        t.Equal("stream: the mesh's group", Word(WordAt(bytes, 2)), Word(key.group));
        t.Equal("stream: the mesh's type", Word(WordAt(bytes, 5)), Word(key.type));
        t.Equal("stream: objects", WordAt(bytes, 6), 1u);
        t.Equal("stream: the class", Word(WordAt(bytes, 7)), Word(cGeometryNode::kTypeId));

        t.Equal("stream: read to its end", ReadResource(bytes, static_cast<cISGResource *>(read.Get())), true);
        t.Equal("name", OrNone(static_cast<cISGResource *>(read.Get())->GetName()), "golden_leaf_gmnd");
        cIGeometryDataContainer *container = nullptr;
        if (t.True("the node read has a mesh", read->GetContainer(&container) && container)) {
            t.True("the one written", container->GetResource() == static_cast<cISGResource *>(&mesh));
            container->Release();
        }
        t.Equal("the mesh is unchanged", gmdcsum::Summarize(mesh).Line(), summary);
        t.Equal("its first name", OrNone(read->GetNameA(0)), "morph");
        t.Equal("its second name", OrNone(read->GetNameB(0)), "leaf");
        if (t.Equal("transforms", read->mTransforms.size(), 1u)) {
            float moved[3];
            std::memcpy(moved, &read->mTransforms[0], sizeof moved);
            t.True("the transform", moved[0] == 1 && moved[1] == 2 && moved[2] == 3);
        }
        if (t.Equal("what to draw", read->mElements.size(), 1u)) {
            const cGeometryNodeElement &element = read->mElements[0];
            t.Equal("its name", OrNone(read->GetElementName(0)), "leaf");
            t.Equal("drawn as triangles", element.mPrimitiveType, 3u);
            t.Equal("how many", element.mPrimitiveCount, 1u);
            t.Equal("corners", element.mVertexCount, 3u);
            t.Equal("bytes of a corner", element.mStride0, 12u);
            t.Equal("its place in the drawing order", element.mDrawOrder, 7u);
        }
        t.Equal("elements of its name", read->CountSubset("leaf"), 1u);
        t.Equal("elements of no other", read->CountSubset("stem"), 0u);
        resources.ForgetResource(key);
        t.Equal("the mesh is forgotten", resources.IsResourceCached(key) != 0, false);
    }
    ReleaseContainer(mesh);
}

} // namespace golden::resources

namespace golden {

// The classes the readers make by their class id, besides the mesh container's.
std::vector<lotworld::ClassEntry> ResourceClasses()
{
    using lotworld::Factory;
    using namespace nGZSceneGraph;
    std::vector<lotworld::ClassEntry> classes = SceneGraphClasses();
    constexpr uint32_t kTransformNode = 0x65246462;
    classes.push_back({kTransformNode, reinterpret_cast<Factory>(&cTransformNode::Create)});
    classes.push_back({cDataListExtension::kClassId, reinterpret_cast<Factory>(&cDataListExtension::Create)});
    classes.push_back({cDataListItem::kClassId, reinterpret_cast<Factory>(&cDataListItem::Create)});
    classes.push_back({cTagExtension::kClassId, reinterpret_cast<Factory>(&cTagExtension::Create)});
    classes.push_back({cBoneDataExtension::kClassId, reinterpret_cast<Factory>(&cBoneDataExtension::Create)});
    return classes;
}

Area ResourceTests()
{
    return {"Scene graph resources",
            {
                {"a material survives its stream", resources::Material},
                {"a material's X, Y and Z properties join", resources::MaterialVectors},
                {"a texture survives its stream in six formats", resources::Texture},
                {"a texture's pixels", resources::TexturePixels},
                {"a large texture can be read without its top level", resources::TextureReduction},
                {"a tree of nodes survives its stream", resources::NodeTree},
                {"nodes keep their extensions", resources::NodeExtensions},
                {"a shape keeps its materials, groups and levels", resources::Shape},
                {"a geometry node finds its mesh by key", resources::GeometryNode},
            }};
}

} // namespace golden
