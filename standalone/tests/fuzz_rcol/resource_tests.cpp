// Scene graph resources (RCOL streams: TXMT, TXTR, CRES, SHPE, GMDC, ANIM) that are cut off, damaged or read from a
// stream that fails. Each sample is made through the engine's own classes and written by its writer.
#include "areas.h"

#include "cas_sg/engine.h"
#include "world/mesh_container.h"
#include "world/scenegraph_suite.h"

#include "sg/cAnimResource.h"
#include "sg/cImageData.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cResourceNode.h"
#include "sg/cShape.h"

#include <algorithm>
#include <cstdio>
#include <exception>
#include <memory>
#include <string>

namespace golden {
namespace {

using namespace nGZSceneGraph;
using namespace rcol;

// A stream over bytes whose `failAt`th read call fails, alone or with all that follow.
class FlakyIn final : public cRZIStream {
public:
    FlakyIn(const Bytes &bytes, uint32_t failAt = ~0u, bool forGood = false)
        : mBytes(bytes), mFailAt(failAt), mForGood(forGood)
    {
    }
    uint32_t GetVoid(void *data, uint32_t size) override
    {
        const uint32_t call = mCalls++;
        if ((mForGood && mFailed) || call == mFailAt || size > mBytes.size() - mAt) return mFailed = 1, 0;
        std::memcpy(data, mBytes.data() + mAt, size);
        mAt += size;
        return 1;
    }
    uint32_t Skip(uint32_t count) override
    {
        if (count > mBytes.size() - mAt) return mFailed = 1, 0;
        mAt += count;
        return 1;
    }
    uint32_t GetError() override { return mFailed; }

    const Bytes &mBytes;
    size_t mAt = 0;
    uint32_t mCalls = 0, mFailAt, mFailed = 0;
    bool mForGood;
};

Bytes Write(cISGResource *resource)
{
    MemoryOut stream;
    stream.AddRef();
    cGZPersistBinaryWriter writer;
    writer.mRefCount = 1;
    writer.WriteRoot(resource, &stream, nullptr);
    return stream.mBytes;
}

struct Outcome {
    bool threw = false;
    bool atEnd = false; // the reader took exactly the bytes, with no failed read
    bool failed = false;
    uint32_t calls = 0;
    Bytes again; // what the object read writes
};

// ---- the samples -----------------------------------------------------------------------------------------------

// A counted resource of the engine's.
struct Object {
    std::shared_ptr<void> hold;
    cISGResource *resource = nullptr;
};
template <class T> Object Holding(T *object, cISGResource *resource)
{
    object->AddRef();
    return {std::shared_ptr<void>(object, [](void *p) { static_cast<T *>(p)->Release(); }), resource};
}
Object NewMaterial()
{
    auto *const made = cMaterialDefinition::Create();
    return Holding(made, made->GetResource());
}
Object NewTexture()
{
    auto *const made = cImageData::Create();
    return Holding(made, made->GetResource());
}
Object NewNode()
{
    auto *const made = cResourceNode::Create();
    return Holding(made, made->GetResource());
}
Object NewShape()
{
    auto *const made = cShape::Create();
    return Holding(made, made->GetResource());
}
Object NewMesh()
{
    MeshContainer &made = NewContainer();
    return {std::shared_ptr<void>(&made, [](void *p) { ReleaseContainer(*static_cast<MeshContainer *>(p)); }),
            static_cast<cISGResource *>(&made)};
}
Object NewAnimation()
{
    auto *const made = new nGZSceneDBAnim::cAnimResource;
    cISGResource *const resource = made;
    resource->AddRef();
    return {std::shared_ptr<void>(resource, [](void *p) { static_cast<cISGResource *>(p)->Release(); }), resource};
}

Object MaterialSample()
{
    const Object object = NewMaterial();
    auto *const face = static_cast<cIMaterialDefinition *>(object.hold.get());
    object.resource->AssignAndSubmit("fuzz_brick_txmt", nullptr);
    face->SetMaterialName("fuzz_brick");
    face->SetMaterialType("StandardMaterial");
    face->SetProperty("stdMatDiffCoef", "0.8,0.7,0.6");
    face->SetProperty("stdMatAlphaBlendMode", "blend");
    face->AddTextureByName("brick-red");
    face->AddTextureByName("brick-bump");
    return object;
}

Object TextureSample()
{
    const Object object = NewTexture();
    auto *const image = static_cast<cIImageData *>(object.hold.get());
    object.resource->AssignAndSubmit("fuzz_wall_txtr", nullptr);
    image->Init(16, 8, 5, 1, 2.0f, 1); // 32 bits
    image->SetName("fuzz_wall");
    for (uint32_t level = 0; level < image->LevelCount(); ++level)
        for (uint32_t i = 0; i < image->LevelBytes(level); ++i)
            image->LevelData(level)[i] = static_cast<uint8_t>(i * 7 + level * 31 + 1);
    return object;
}

Object NodeSample()
{
    const Object object = NewNode();
    auto *const node = static_cast<cResourceNode *>(object.hold.get());
    object.resource->AssignAndSubmit("fuzz_skeleton_cres", nullptr);
    node->SetTag("root");
    return object;
}

Object ShapeSample()
{
    const Object object = NewShape();
    auto *const shape = static_cast<cIShape *>(object.hold.get());
    object.resource->AssignAndSubmit("fuzz_chair_shpe", nullptr);
    const int32_t levels[] = {0, 2, 4};
    shape->SetLods(3, levels);
    shape->BindMaterial("fuzz_wood", "frame");
    shape->BindMaterial("fuzz_cloth", "seat");
    return object;
}

Object MeshSample()
{
    const Object object = NewMesh();
    auto &mesh = *static_cast<MeshContainer *>(object.hold.get());
    object.resource->AssignAndSubmit("fuzz_leaf_gmdc", nullptr);
    static constexpr float kCorners[3][3] = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0.5f}};
    static constexpr uint16_t kTriangle[] = {2, 0, 1};
    mesh.AddLinkage();
    const uint32_t positions = mesh.AddElement(0x5b830781, 0, 2, 0); // three floats
    mesh.SetElementData(positions, 3, kCorners, sizeof kCorners, nullptr, 0);
    mesh.AddLinkageElement(0, static_cast<uint16_t>(positions));
    mesh.SetLinkageReferencedSize(0, 3);
    mesh.AddGroup(2, "leaf", 0, 7);
    mesh.SetGroupVertexIndices(0, kTriangle, 3);
    const cGeometryTransform bone{{1, 2, 3}, {0, 0, 0, 1}};
    mesh.AddTransform(&bone);
    mesh.AddNamePair("morph", "leaf");
    return object;
}

Object AnimationSample()
{
    const Object object = NewAnimation();
    object.resource->AssignAndSubmit("fuzz_walk_anim", nullptr);
    return object;
}

struct Kind {
    const char *name;
    Object (*sample)();
    Object (*fresh)();
};
constexpr Kind kTxmt{"TXMT", &MaterialSample, &NewMaterial}, kTxtr{"TXTR", &TextureSample, &NewTexture},
    kCres{"CRES", &NodeSample, &NewNode}, kShpe{"SHPE", &ShapeSample, &NewShape}, kGmdc{"GMDC", &MeshSample, &NewMesh},
    kAnim{"ANIM", &AnimationSample, &NewAnimation};

Bytes SampleBytes(const Kind &kind)
{
    const Object object = kind.sample();
    return Write(object.resource);
}

// Reads bytes into a new object and writes what was made of them.
Outcome Read(const Kind &kind, const Bytes &bytes, uint32_t failAt = ~0u, bool forGood = false)
{
    Outcome outcome;
    const Object object = kind.fresh();
    FlakyIn stream(bytes, failAt, forGood);
    stream.AddRef();
    try {
        cGZPersistBinaryReader reader;
        reader.mRefCount = 1;
        reader.ReadRoot(object.resource, &stream, nullptr);
        outcome.atEnd = stream.mAt == bytes.size() && !stream.mFailed;
        if (outcome.atEnd) outcome.again = Write(object.resource);
    } catch (const std::exception &) {
        outcome.threw = true;
    }
    outcome.failed = stream.mFailed != 0;
    outcome.calls = stream.mCalls;
    return outcome;
}

// How a read ended: "threw" (the reader gave up with an exception), "short" (it came back without having taken the bytes
// as they are), "same" (the object read writes the bytes again) or "differs" (it writes others).
std::string How(const Outcome &outcome, const Bytes &original)
{
    if (outcome.threw) return "threw";
    if (!outcome.atEnd) return "short";
    return outcome.again == original ? "same" : "differs";
}

size_t Find(const Bytes &bytes, const std::string &text)
{
    const auto at = std::search(bytes.begin(), bytes.end(), text.begin(), text.end());
    return at == bytes.end() ? bytes.size() : static_cast<size_t>(at - bytes.begin());
}
size_t After(const Bytes &bytes, const std::string &text) { return Find(bytes, text) + text.size(); }

Bytes With(Bytes bytes, size_t at, uint32_t value)
{
    Put32(bytes, at, value);
    return bytes;
}

void SoundRecords(Test &t)
{
    const std::pair<const Kind *, size_t> kinds[] = {{&kTxmt, 191}, {&kTxtr, 829}, {&kCres, 150},
                                                     {&kShpe, 193}, {&kGmdc, 270}, {&kAnim, 136}};
    for (const auto &[kind, size] : kinds) {
        const Bytes bytes = SampleBytes(*kind);
        t.Equal(std::string(kind->name) + ": bytes", bytes.size(), size);
        t.Equal(std::string(kind->name) + ": read and written again", How(Read(*kind, bytes), bytes), "same");
    }
}

// A stream that gives out after the version word and before the resource count leaves the version word as the count
// (four billion resources): see notes/feedback/261227v.md. Those lengths, and that read call, are left out.
constexpr size_t kCountFirst = 4, kCountEnd = 8;
constexpr uint32_t kCountCall = 1;

// Every length short of the whole (or of `limit`), from a stream that gives nothing more once it has run out.
void Cuts(Test &t, const Kind &kind, size_t limit = ~size_t{0})
{
    const Bytes bytes = SampleBytes(kind);
    limit = (std::min)(limit, bytes.size());
    size_t tried = 0, threw = 0, came = 0;
    for (size_t length = 0; length < limit; ++length) {
        if (length >= kCountFirst && length < kCountEnd) continue;
        const Outcome outcome = Read(kind, Cut(bytes, length), ~0u, true);
        const std::string how = How(outcome, bytes);
        ++tried;
        threw += how == "threw";
        came += how == "short" && outcome.failed;
    }
    t.Equal("cuts tried", tried, limit - 4);
    t.Equal("cuts that make the reader throw", threw, 0);
    t.Equal("cuts that come back with the stream's error set", came, tried);
    t.Equal("the sound record still reads", How(Read(kind, bytes), bytes), "same");
}
void CutMaterial(Test &t) { Cuts(t, kTxmt); }
// Past the image's header a cut record gets the "missing texture" placeholder drawn, which needs a graphics device.
void CutTexture(Test &t) { Cuts(t, kTxtr, 104); }
void CutNode(Test &t) { Cuts(t, kCres); }
void CutShape(Test &t) { Cuts(t, kShpe); }
void CutMesh(Test &t) { Cuts(t, kGmdc); }
void CutAnimation(Test &t) { Cuts(t, kAnim); }

// The Nth read call and every one after it fails, for every N below `limit`.
void Stops(Test &t, const Kind &kind, uint32_t calls, uint32_t limit = ~0u)
{
    const Bytes bytes = SampleBytes(kind);
    const Outcome whole = Read(kind, bytes);
    t.Equal("read calls of the sound record", whole.calls, calls);
    limit = (std::min)(limit, whole.calls);
    size_t tried = 0, threw = 0, seen = 0, same = 0;
    for (uint32_t call = 0; call < limit; ++call) {
        if (call == kCountCall) continue;
        const Outcome outcome = Read(kind, bytes, call, true);
        ++tried;
        threw += outcome.threw;
        seen += outcome.failed;
        same += How(outcome, bytes) == "same";
    }
    t.Equal("calls tried", tried, limit - 1);
    t.Equal("failures the reader threw at", threw, 0);
    t.Equal("failures the stream shows", seen, tried);
    t.Equal("failed reads that look whole", same, 0);
    t.Equal("the sound record still reads", How(Read(kind, bytes), bytes), "same");
}
void StopMaterial(Test &t) { Stops(t, kTxmt, 32); }
void StopTexture(Test &t) { Stops(t, kTxtr, 41, 17); }
void StopNode(Test &t) { Stops(t, kCres, 29); }
void StopShape(Test &t) { Stops(t, kShpe, 44); }
void StopMesh(Test &t) { Stops(t, kGmdc, 57); }
void StopAnimation(Test &t) { Stops(t, kAnim, 32); }

void MaterialCounts(Test &t)
{
    const Bytes bytes = SampleBytes(kTxmt);
    const size_t properties = After(bytes, "StandardMaterial"), textures = After(bytes, "0.8,0.7,0.6");
    t.Equal("the property count", Get32(bytes, properties), 2);
    t.Equal("the texture count", Get32(bytes, textures), 2);
    // A property too many reads the texture list as text; a texture too many runs out of record.
    for (const auto &[at, more] : {std::pair{properties, "threw"}, std::pair{textures, "short"}}) {
        for (const uint32_t claimed : {0xffffffffu, 0x7fffffffu})
            t.Equal("a huge count", How(Read(kTxmt, With(bytes, at, claimed), ~0u, true), bytes), "threw");
        t.Equal("one more than there are", How(Read(kTxmt, With(bytes, at, 3), ~0u, true), bytes), more);
    }
    t.Equal("no textures leaves bytes over", How(Read(kTxmt, With(bytes, textures, 0)), bytes), "short");
    t.Equal("the sound record still reads", How(Read(kTxmt, bytes), bytes), "same");
}

void TextureFields(Test &t)
{
    const Bytes bytes = SampleBytes(kTxtr);
    const size_t width = After(bytes, "fuzz_wall_txtr");
    t.Equal("the width", Get32(bytes, width), 16);
    t.Equal("the height", Get32(bytes, width + 4), 8);
    t.Equal("the levels", Get32(bytes, width + 12), 5);
    t.Equal("the entries", Get32(bytes, width + 20), 1);
    for (const uint32_t claimed : {0x7fffffffu, 0xffffffffu}) {
        t.Equal("a huge entry count", How(Read(kTxtr, With(bytes, width + 20, claimed)), bytes), "threw");
    }
    // A width the pixel count overflows on is not refused; the record is not taken as it stands.
    t.Equal("a width of 2^31 - 1", How(Read(kTxtr, With(bytes, width, 0x7fffffffu)), bytes), "short");
    t.Equal("the sound record still reads", How(Read(kTxtr, bytes), bytes), "same");
}

void MeshCounts(Test &t)
{
    const Bytes bytes = SampleBytes(kGmdc);
    const size_t elements = After(bytes, "fuzz_leaf_gmdc"), data = elements + 24, group = Find(bytes, "\x04leaf") - 12;
    t.Equal("the element count", Get32(bytes, elements), 1);
    t.Equal("the element's bytes", Get32(bytes, data), 36);
    t.Equal("the group count", Get32(bytes, group), 1);
    for (const size_t at : {elements, data, group}) {
        for (const uint32_t claimed : {0xffffffffu, 0x7fffffffu})
            t.Equal("a huge count", How(Read(kGmdc, With(bytes, at, claimed), ~0u, true), bytes), "threw");
    }
    t.Equal("a byte less of element data", How(Read(kGmdc, With(bytes, data, 35), ~0u, true), bytes), "short");
    t.Equal("the sound record still reads", How(Read(kGmdc, bytes), bytes), "same");
}

void ShapeCounts(Test &t)
{
    const Bytes bytes = SampleBytes(kShpe);
    const size_t bindings = Find(bytes, "\x05" "frame") - 4;
    const size_t levels = Find(bytes, std::string("\x03\0\0\0\0\0\0\0\x02\0\0\0\x04\0\0\0", 16));
    t.Equal("the binding count", Get32(bytes, bindings), 2);
    t.True("the levels are there", levels < bytes.size());
    // Levels past the record's end are asked for one at a time; a huge count is not run (it ends when memory does).
    for (const uint32_t claimed : {0x1000u, 0x10000u})
        t.Equal("more levels than are there", How(Read(kShpe, With(bytes, levels, claimed), ~0u, true), bytes), "short");
    // The binding count is read as signed: a negative one means none.
    t.Equal("a negative binding count", How(Read(kShpe, With(bytes, bindings, 0xffffffffu), ~0u, true), bytes), "short");
    t.Equal("one binding fewer", How(Read(kShpe, With(bytes, bindings, 1), ~0u, true), bytes), "short");
    t.Equal("the sound record still reads", How(Read(kShpe, bytes), bytes), "same");
}

// The version word after a record's name, set to none and to one far in the future.
void Versions(Test &t)
{
    struct Row {
        const Kind *kind;
        const char *record, *none, *future;
    };
    for (const Row &row : {Row{&kTxmt, "cMaterialDefinition", "threw", "same"},
                           Row{&kGmdc, "cGeometryDataContainer", "short", "short"},
                           Row{&kCres, "cResourceNode", "short", "same"},
                           Row{&kAnim, "cAnimResource", "short", "same"}}) {
        const Bytes bytes = SampleBytes(*row.kind);
        const size_t version = After(bytes, row.record) + 4;
        const std::string name = row.kind->name;
        t.Equal(name + ": version 0", How(Read(*row.kind, With(bytes, version, 0), ~0u, true), bytes), row.none);
        t.Equal(name + ": version 2^32 - 1", How(Read(*row.kind, With(bytes, version, 0xffffffffu), ~0u, true), bytes),
                row.future);
    }
}

void NamesNotChecked(Test &t)
{
    for (const Kind *kind : {&kTxmt, &kCres, &kShpe, &kGmdc, &kAnim}) {
        const Bytes bytes = SampleBytes(*kind);
        // The stream's head: the version word, the resource count, the object count and the root's class id.
        Bytes changed = With(bytes, 12, 0x12345678u);
        const Outcome outcome = Read(*kind, changed);
        t.Equal(std::string(kind->name) + ": another class id for the root", How(outcome, bytes), "same");
        changed = bytes;
        changed[Find(changed, "cSGResource")] = 'X';
        t.Equal(std::string(kind->name) + ": another name for the base record", How(Read(*kind, changed), bytes), "same");
    }
}

// Left out (notes/feedback/261227v.md): TXMT and SHPE read as ANIM and GMDC read as CRES and SHPE fault; TXMT and SHPE read
// as GMDC and SHPE read as TXMT take seconds to give up.
void CrossedKinds(Test &t)
{
    struct Row {
        const Kind *from, *to;
        const char *how;
    };
    for (const Row &row : {Row{&kTxmt, &kCres, "short"}, Row{&kTxmt, &kShpe, "short"},
                           Row{&kCres, &kTxmt, "short"}, Row{&kCres, &kShpe, "short"}, Row{&kCres, &kGmdc, "short"},
                           Row{&kCres, &kAnim, "short"}, Row{&kShpe, &kCres, "short"},
                           Row{&kGmdc, &kTxmt, "short"}, Row{&kGmdc, &kAnim, "short"},
                           Row{&kAnim, &kTxmt, "short"}, Row{&kAnim, &kCres, "short"}, Row{&kAnim, &kShpe, "short"},
                           Row{&kAnim, &kGmdc, "short"}})
        t.Equal(std::string(row.from->name) + " read as " + row.to->name,
                How(Read(*row.to, SampleBytes(*row.from), ~0u, true), SampleBytes(*row.from)), row.how);
}

void DamagedPayload(Test &t)
{
    const Bytes texture = SampleBytes(kTxtr), mesh = SampleBytes(kGmdc);
    struct Row {
        const Kind *kind;
        const Bytes *bytes;
        size_t at;
        uint32_t length;
    };
    // The largest level's pixels end eight bytes before the record does; the vertex data follows its length.
    fuzz::Random random(0x1227);
    for (const Row &row : {Row{&kTxtr, &texture, texture.size() - 8 - 512, 512},
                           Row{&kGmdc, &mesh, After(mesh, std::string("$\0\0\0", 4)), 36}}) {
        size_t kept = 0;
        for (int i = 0; i < 40; ++i) {
            Bytes changed = *row.bytes;
            changed[row.at + random.Below(row.length)] ^= static_cast<uint8_t>(1 + random.Below(255));
            kept += How(Read(*row.kind, changed), changed) == "same";
        }
        t.Equal(std::string(row.kind->name) + ": damaged data is taken as it is", kept, 40);
    }
}

} // namespace

Area ResourceFuzz()
{
    return {"scene graph resources",
            {{"sound records of six kinds", SoundRecords},
             {"TXMT: cut at every byte", CutMaterial},
             {"TXTR: cut at every byte of its head", CutTexture},
             {"CRES: cut at every byte", CutNode},
             {"SHPE: cut at every byte", CutShape},
             {"GMDC: cut at every byte", CutMesh},
             {"ANIM: cut at every byte", CutAnimation},
             {"TXMT: a stream that stops at every read", StopMaterial},
             {"TXTR: a stream that stops in its head", StopTexture},
             {"CRES: a stream that stops at every read", StopNode},
             {"SHPE: a stream that stops at every read", StopShape},
             {"GMDC: a stream that stops at every read", StopMesh},
             {"ANIM: a stream that stops at every read", StopAnimation},
             {"TXMT: counts out of range", MaterialCounts},
             {"TXTR: sizes and counts out of range", TextureFields},
             {"GMDC: counts out of range", MeshCounts},
             {"SHPE: counts out of range", ShapeCounts},
             {"version tags from nowhere", Versions},
             {"class ids and record names are not checked", NamesNotChecked},
             {"records read as another kind", CrossedKinds},
             {"damaged pixel and vertex bytes", DamagedPayload}}};
}

} // namespace golden
