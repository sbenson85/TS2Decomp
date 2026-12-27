#pragma once
// Area 4: the scene graph's resources, from bytes made here. An animation is written in the packed form the game ships
// (version 7), read by our cGZPersistBinaryReader into cAnimResourceConst and evaluated; a mesh container is built,
// written by our writer and read back; and the channel strategies blend values of their own.
#include "golden_check.h"
#include "mesh_container.h"

#include "anim_eval_summary.h"
#include "lot_world_load.h"

#include "compgeom/TriangleSet.h"
#include "gz/cGZPersistBinaryReader.h"
#include "gz/cGZPersistBinaryWriter.h"
#include "gz/cGZPersistSurveyorWriter.h"
#include "rz/cRZIStream.h"
#include "rz/cRZOStream.h"
#include "sg/AnimKeyImage.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cChannelData.h"
#include "sg/cChannelStrategy.h"
#include "sg/cChannelStrategyQ.h"
#include "sg/cChannelType.h"
#include "sg/cEventChannelConstProxy.h"
#include "sg/cGeometryDataContainerClass.h"
#include "sg/cIKChainConstProxy.h"
#include "sg/cIKStrategy.h"
#include "sg/cIKTargetConstProxy.h"

#include <algorithm>

namespace golden {

using Bytes = std::vector<uint8_t>;

// The classes reading, writing and evaluating make.
inline const std::vector<lotworld::ClassEntry> &SceneGraphClasses()
{
    using lotworld::Factory;
    using namespace nGZSceneDBAnim;
    static const std::vector<lotworld::ClassEntry> classes = {
        {cIKStrategy7DOF::kClassId, reinterpret_cast<Factory>(&cIKStrategy7DOF::Create)},
        {cChannelStrategy::kClassId, reinterpret_cast<Factory>(&cChannelStrategy::InstanceUnknown)},
        {cChannelStrategyXYZ::kClassId, reinterpret_cast<Factory>(&cChannelStrategyXYZ::InstanceUnknown)},
        {cChannelStrategyQ::kClassId, reinterpret_cast<Factory>(&cChannelStrategyQ::InstanceUnknown)},
        {nGZSceneGraph::cGeometryDataContainer::kClassId,
         reinterpret_cast<Factory>(&nGZSceneGraph::cGeometryDataContainer::Create)},
        {0xfcfe5320, reinterpret_cast<Factory>(&nGZCompGeom::cTriangleSetShape::Create)},
        {0xbb194c78, reinterpret_cast<Factory>(&cGZPersistSurveyorWriter::Create)}, // the writer's notes
    };
    return classes;
}

class MemoryOut final : public cRZOStream {
public:
    uint32_t SetVoid(const void *data, uint32_t size) override
    {
        const auto *const from = static_cast<const uint8_t *>(data);
        mBytes.insert(mBytes.end(), from, from + size);
        return 1;
    }
    uint32_t Flush() override { return 1; }
    uint32_t GetError() override { return 0; }

    template <class T> void Put(const T &value) { SetVoid(&value, sizeof value); }

    Bytes mBytes;
};

class MemoryIn final : public cRZIStream {
public:
    explicit MemoryIn(const Bytes &bytes) : mBytes(bytes) {}

    uint32_t GetVoid(void *data, uint32_t size) override
    {
        if (size > mBytes.size() - mAt) return mFailed = 1, 0;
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

    bool AtEnd() const { return mAt == mBytes.size() && !mFailed; }

private:
    const Bytes &mBytes;
    size_t mAt = 0;
    uint32_t mFailed = 0;
};

// Reads the one resource `bytes` holds, as the scene-graph factory does. Whether it took exactly all of them.
inline bool ReadResource(const Bytes &bytes, nGZSceneGraph::cISGResource *resource)
{
    MemoryIn stream(bytes);
    stream.AddRef(); // a local, as the reader below: balanced counting must not delete it
    cGZPersistBinaryReader reader;
    reader.mRefCount = 1;
    reader.ReadRoot(resource, &stream, nullptr);
    return stream.AtEnd();
}

// A packed animation: the blocks in the order cAnimResourceConst::Read (sg/cAnimResourceConstLoad.cpp) lays them out.
class PackedAnimation {
public:
    static constexpr uint16_t kLength = 100; // ticks

    // The key formats used, by their number in a component's description (image::KeyBytesV6).
    enum KeyKind : uint32_t {
        kAngleKeys = 0x0,       // int16 values in 128ths of a degree, one every 33 1/3 ticks
        kSmallTimedKeys = 0x6,  // a 15-bit time and a 17-bit value in 2048ths, tangents in and out
        kFloatTimedKeys = 0x12, // a 16-bit time and a float, tangents in and out
    };
    // Index in ChannelTypeTable's list.
    enum ChannelKind : uint32_t { kFloat = 0, kVector = 1, kRotation = 3 };

    struct Curve {
        KeyKind kind;
        uint16_t count;
        Bytes keys;

        static Curve Angles(std::initializer_list<int16_t> values)
        {
            Curve curve{kAngleKeys, uint16_t(values.size()), {}};
            for (const int16_t value : values) curve.Put(value);
            return curve;
        }
        struct Key {
            uint16_t time;
            float value;
            uint16_t in = 0, out = 0; // packed tangents: 2^(bits 10 to 14, less 21) times bits 0 to 9 over 1024
        };
        static Curve Floats(std::initializer_list<Key> keys)
        {
            Curve curve{kFloatTimedKeys, uint16_t(keys.size()), {}};
            for (const Key &key : keys) {
                curve.Put(key.time);
                curve.Put(key.value);
                curve.Put(key.in);
                curve.Put(key.out);
            }
            return curve;
        }
        static Curve Small(std::initializer_list<Key> keys)
        {
            Curve curve{kSmallTimedKeys, uint16_t(keys.size()), {}};
            for (const Key &key : keys) {
                curve.Put(uint32_t(int32_t(key.value * 2048) << 15) | key.time);
                curve.Put(key.in);
                curve.Put(key.out);
            }
            return curve;
        }
        template <class T> void Put(T value)
        {
            const auto *const from = reinterpret_cast<const uint8_t *>(&value);
            keys.insert(keys.end(), from, from + sizeof value);
        }
    };
    struct Channel {
        std::string name;
        ChannelKind kind;
        std::vector<Curve> curves;
    };
    struct Event {
        uint16_t time;
        int16_t value;
        std::string name;
    };

    std::string name;
    std::vector<Channel> channels;
    std::vector<Event> events;

    // One target ("body") that has the channels and one arm chain with one target of its own.
    Bytes Image() const
    {
        using namespace nGZSceneDBAnim;
        const std::string owner = "golden", body = "body";
        MemoryOut out;
        uint8_t header[sizeof(image::Header)] = {};
        const auto set = [&header](size_t at, auto value) { std::memcpy(header + at, &value, sizeof value); };
        set(offsetof(image::Header, lengthTicks), kLength);
        set(offsetof(image::Header, channelCount), uint16_t(1));
        set(offsetof(image::Header, eventKeyCount), uint16_t(events.size()));
        set(offsetof(image::Header, nameLength), uint8_t(owner.size()));
        set(offsetof(image::Header, version), uint8_t(7));
        set(offsetof(image::Header, flags), uint32_t(name.size() << 24 | 1));
        set(offsetof(image::Header, rate), 30.0f);
        set(offsetof(image::Header, duration), float(kLength));
        set(offsetof(image::Header, turnAngle), 1.5f);
        set(offsetof(image::Header, authoredScale), 1.0f);
        set(offsetof(image::Header, growthSide), -1.0f);
        out.SetVoid(header, sizeof header);
        PutText(out, name);
        PutText(out, owner);
        PutPadding(out, (name.size() - 2 + owner.size()) & 3);

        image::ChannelRecord record{};
        record.keyChannelCount = uint16_t(channels.size());
        record.chainCount = 1;
        record.nameLength = uint16_t(body.size());
        record.mSmallChannels = 1;
        out.Put(record);
        PutText(out, body);
        PutPadding(out, (body.size() + 1) % 4);

        size_t names = 0;
        for (const Channel &channel : channels) {
            image::ElementV6 element{};
            element.unknown8 = NameCrc(channel.name);
            constexpr uint32_t kNoChain = 0xf;
            element.flags = kLength | uint32_t(channel.kind) << 22 | kNoChain << 25 |
                            uint32_t(channel.curves.size()) << 29;
            out.Put(element);
            names += channel.name.size() + 1;
        }
        for (const Channel &channel : channels) PutText(out, channel.name);
        PutPadding(out, names % 4);
        for (const Channel &channel : channels)
            for (const Curve &curve : channel.curves)
                out.Put(image::Component{uint32_t(curve.count) | uint32_t(curve.kind) << 16, nullptr});
        for (const Channel &channel : channels)
            for (const Curve &curve : channel.curves) out.SetVoid(curve.keys.data(), uint32_t(curve.keys.size()));

        uint8_t chain[sizeof(cIKChainConstProxy)] = {}, target[sizeof(cIKTargetConstProxy)] = {};
        const auto place = [](uint8_t *in, size_t at, auto value) { std::memcpy(in + at, &value, sizeof value); };
        place(chain, offsetof(cIKChainConstProxy, mTargetCount), uint16_t(1));
        place(chain, offsetof(cIKChainConstProxy, mName), NameCrc("arm"));
        place(chain, offsetof(cIKChainConstProxy, mRefClassId), uint32_t(cIKStrategy7DOF::kClassId));
        place(chain, offsetof(cIKChainConstProxy, mName3), NameCrc("hand"));
        out.SetVoid(chain, sizeof chain);
        place(target, offsetof(cIKTargetConstProxy, mName), NameCrc("cup"));
        out.SetVoid(target, sizeof target);

        for (const Event &event : events) {
            uint8_t key[0xe] = {}; // cEventKeyConst's: a vtable, then packed fields
            place(key, 4, event.time);
            place(key, 6, event.value);
            place(key, 8, uint16_t(event.name.size()));
            out.SetVoid(key, sizeof key);
        }
        for (const Event &event : events) PutText(out, event.name);
        return out.mBytes;
    }

    // The image in a resource's stream: what the writer's root holds, one object, and its two type records.
    Bytes Stream() const
    {
        MemoryOut out;
        out.SetUint32(0xffff0001); // the stream's version
        out.SetUint32(0);          // no other resources
        out.SetUint32(1);
        out.SetUint32(nGZSceneDBAnim::cAnimResourceConst::kTypeId);
        PutType(out, "cAnimResourceConst", nGZSceneDBAnim::cAnimResourceConst::kTypeId, 7);
        PutType(out, "cSGResource", 0, 2);
        out.SetRZCharStr(name.c_str());
        const Bytes image = Image();
        out.SetUint32(uint32_t(image.size()));
        out.SetVoid(image.data(), uint32_t(image.size()));
        return out.mBytes;
    }

    // Any number that differs by name does: the reader takes it as it is.
    static uint32_t NameCrc(const std::string &text)
    {
        uint32_t crc = 0;
        for (const char c : text) crc = crc * 31 + uint8_t(c);
        return crc;
    }

private:
    static void PutText(MemoryOut &out, const std::string &text)
    {
        out.SetVoid(text.c_str(), uint32_t(text.size() + 1));
    }
    static void PutPadding(MemoryOut &out, size_t count)
    {
        for (size_t i = 0; i < count; ++i) out.SetUint8(0);
    }
    static void PutType(MemoryOut &out, const char *typeName, uint32_t typeId, uint32_t version)
    {
        out.SetRZCharStr(typeName);
        out.SetUint32(typeId);
        out.SetUint32(version);
    }
};

class SceneGraphSuite {
public:
    explicit SceneGraphSuite(Report &report) : mReport(report) {}

    void Run()
    {
        nGZSceneGraph::cStringPool::Instance()->Init();
        mReport.Suite("animation");
        Animation();
        mReport.Suite("blending");
        Blending();
        mReport.Suite("mesh");
        Mesh();
    }

private:
    using Curve = PackedAnimation::Curve;
    using Data = nGZSceneDBAnim::cIChannelData;

    static Data &NewData(nGZSceneDBAnim::cIChannelType *type, std::initializer_list<float> values)
    {
        void *face = nullptr;
        nGZSceneDBAnim::cChannelData::Create()->QueryInterface(Data::kIid, &face);
        Data &data = *static_cast<Data *>(face);
        if (type) data.SetType(type);
        if (values.size()) data.SetValues(values.begin());
        return data;
    }

    // ---- the animation ----

    static PackedAnimation Wave()
    {
        // A tangent of 1/16 a tick: 2^(18 - 21) * 512 / 1024.
        constexpr uint16_t kSixteenth = 18 << 10 | 512, kMinusSixteenth = 0x8000 | kSixteenth;
        PackedAnimation wave;
        wave.name = "wave";
        wave.channels = {
            {"root", PackedAnimation::kVector,
             {Curve::Floats({{0, 0}, {100, 8}}), // flat at both ends: a smooth step
              Curve::Floats({{0, 2.5f}}),        // does not move
              Curve::Floats({{0, 0, 0, kSixteenth}, {32, 2, kSixteenth, kSixteenth}, {100, 1, kMinusSixteenth, 0}})}},
            {"head", PackedAnimation::kRotation,
             {Curve::Angles({0}), Curve::Angles({0}), Curve::Angles({0, 1920, 5760, 11520})}}, // up to a quarter turn
            {"spine", PackedAnimation::kRotation,
             {Curve::Angles({0, 2560, 5120, 2560}), Curve::Angles({-300, 700, -1100, 1500}), Curve::Angles({3840})}},
            {"blink", PackedAnimation::kFloat,
             {Curve::Small({{10, -1}, {20, 1.5f, 0, kMinusSixteenth}, {90, 0.25f}})}},
        };
        wave.events = {{25, 1, "step"}, {75, -2, "done"}};
        return wave;
    }

    void Animation()
    {
        using namespace nGZSceneDBAnim;
        const PackedAnimation wave = Wave();
        const Bytes stream = wave.Stream();
        auto *const resource = static_cast<nGZSceneGraph::cISGResource *>(cAnimResourceConst::Create());
        void *face = nullptr;
        resource->QueryInterface(cAnimResourceConst::kIid, &face);
        cIAnimResourceConst &anim = *static_cast<cIAnimResourceConst *>(face);
        mReport.Equal("the reader takes the whole stream", ReadResource(stream, resource), true);
        mReport.Equal("its name", anim.NameText(), "wave");
        mReport.Float("its length", anim.Length(), 100);
        mReport.Equal("its targets", anim.TargetCount(), 1);
        cIAnimTarget &body = *animsum::TargetAt(anim, 0);
        mReport.Equal("the target's name", body.NameText(), "body");
        mReport.Equal("its channels and chains",
                      Report::List(std::vector<uint32_t>{body.ChannelsCount(), body.ChainsCount()}), "4 1");
        mReport.Equal("the chain has its strategy", body.ChainsAtConst(0)->GetRef() != nullptr, true);

        Data &data = NewData(nullptr, {});
        cISharedChannelCubicKeys &root = *animsum::ChannelAt(body, 0);
        // The smooth step from 0 to 8 is 8 * (3 s^2 - 2 s^3).
        mReport.Floats("the root at the start", Compose(root, data, 0).data(), {0, 2.5f, 0});
        mReport.Floats("the root at tick 16", Compose(root, data, 16).data(), {0.548863947f, 2.5f, 1});
        mReport.Floats("the root at tick 25", Compose(root, data, 25).data(), {1.25f, 2.5f, 1.5625f});
        mReport.Floats("the root at tick 50", Compose(root, data, 50).data(), {4, 2.5f, 2.65409374f});
        mReport.Floats("the root at the end", Compose(root, data, 100).data(), {8, 2.5f, 1});
        mReport.Floats("the root past the end", Compose(root, data, 140).data(), {8, 2.5f, 1});

        cISharedChannelCubicKeys &head = *animsum::ChannelAt(body, 1), &spine = *animsum::ChannelAt(body, 2);
        mReport.Floats("the head at the start", Compose(head, data, 0).data(), {0, 0, 0, 1});
        mReport.Floats("the head on its second key", Compose(head, data, 33).data(), {0, 0, 0.13052619f, 0.9914448f});
        mReport.Floats("the head at tick 50", Compose(head, data, 50).data(), {0, 0, 0.26267052f, 0.9648856f});
        mReport.Floats("the head at a quarter turn", Compose(head, data, 100).data(), {0, 0, 0.7071068f, 0.70710677f});
        mReport.Floats("the spine at tick 47.5", Compose(spine, data, 47.5f).data(),
                       {0.23827258f, 0.06090974f, 0.25679156f, 0.934652f});

        cISharedChannelCubicKeys &blink = *animsum::ChannelAt(body, 3);
        mReport.Float("the blink before its first key", Compose(blink, data, 5)[0], -1);
        mReport.Float("the blink at tick 15", Compose(blink, data, 15)[0], 0.25f);
        mReport.Float("the blink at tick 55", Compose(blink, data, 55)[0], 0.328125f);
        mReport.Float("the blink after its last key", Compose(blink, data, 95)[0], 0.25f);

        Digest everyTick;
        for (uint32_t c = 0; c < body.ChannelsCount(); ++c)
            for (int tick = 0; tick <= 200; ++tick)
                for (const float value : Compose(*animsum::ChannelAt(body, c), data, float(tick) / 2))
                    everyTick.Add(value);
        mReport.Equal("every channel every half tick", everyTick, "2412:2bcb19dae124997a");

        auto &events = *static_cast<cIEventChannel *>(anim.EventChannelConst());
        mReport.Equal("the events", events.Count(), 2);
        const auto nameAt = [&](int index) { return static_cast<cIEventKey *>(events.GetAt(index))->GetName(); };
        mReport.Equal("the first after tick 25", nameAt(events.FirstAfter(25, 0)), "done");
        mReport.Equal("the first at it or after", nameAt(events.FirstAtOrAfter(25, 0)), "step");
        mReport.Equal("the whole animation", animsum::Summarize(anim, data).Line(),
                      "H575:d74fed5d6d6b3b47 T1:f90cc0047186bcc5 C4:c6fe6db372cba1e8 K24:e1daa9d80522360b "
                      "I1:b27c46ff08a259e4 E2:5c2df57608cf79ca V310:e478686d8f205f03 all:4ff9258bd72acf66");
        data.Release();
        anim.Release();
    }

    // The channel's composed value at `time`, its keys looked for from the first.
    static std::vector<float> Compose(nGZSceneDBAnim::cISharedChannel &channel, Data &data, float time)
    {
        int32_t ids[animsum::kMaxKeyChannels] = {};
        bool done = false;
        return animsum::Compose(channel, data, time, ids, &done);
    }

    // ---- blending ----

    static nGZSceneDBAnim::cIChannelStrategy &StrategyOf(void *unknown)
    {
        void *face = nullptr;
        static_cast<cIGZUnknown *>(unknown)->QueryInterface(nGZSceneDBAnim::cIChannelStrategy::kIid, &face);
        return *static_cast<nGZSceneDBAnim::cIChannelStrategy *>(face);
    }
    // The strategies' interface names the data's face by its generated class, which has the same slots.
    static ifaces::cIChannelData *Face(Data &data) { return reinterpret_cast<ifaces::cIChannelData *>(&data); }

    void Blending()
    {
        using namespace nGZSceneDBAnim;
        cIChannelType *const vector = cChannelTypeF3::Instance(), *const rotation = cChannelTypeQ::Instance();
        Data &a = NewData(vector, {1, 2, 3}), &b = NewData(vector, {5, 6, 11}), &c = NewData(vector, {-8, 0, 16}),
             &out = NewData(vector, {});
        ifaces::cIChannelData *const sources[] = {Face(a), Face(b), Face(c)};
        const float weights[] = {1, 2, 1};
        cIChannelStrategy &plain = StrategyOf(cChannelStrategy::InstanceUnknown());
        plain.Blend2(Face(out), Face(a), 0.25f, Face(b), 0.75f, false);
        mReport.Floats("two vectors, a quarter and three", out.GetSource(), {4, 5, 9});
        plain.Blend2(Face(out), Face(a), 1, Face(b), 3, true);
        mReport.Floats("the same by weights to normalise", out.GetSource(), {4, 5, 9});
        plain.Blend(Face(out), 3, sources, weights);
        mReport.Floats("three vectors summed", out.GetSource(), {3, 14, 41});
        plain.BlendNormalized(Face(out), 3, sources, weights, true);
        mReport.Floats("three vectors averaged", out.GetSource(), {0.75f, 3.5f, 10.25f});
        plain.Negate(Face(out), Face(b));
        mReport.Floats("a vector negated", out.GetSource(), {-5, -6, -11});
        plain.Clear(Face(out));
        mReport.Floats("a vector cleared", out.GetSource(), {0, 0, 0});

        constexpr float kHalf = 0.70710677f;
        Data &still = NewData(rotation, {0, 0, 0, 1}), &quarter = NewData(rotation, {0, 0, kHalf, kHalf}),
             &pitched = NewData(rotation, {kHalf, 0, 0, kHalf}), &turned = NewData(rotation, {});
        ifaces::cIChannelData *const rotations[] = {Face(still), Face(quarter), Face(pitched)};
        cIChannelStrategy &turning = StrategyOf(cChannelStrategyQ::InstanceUnknown());
        turning.Blend2(Face(turned), Face(still), 0.5f, Face(quarter), 0.5f, false);
        mReport.Floats("half way to a quarter turn", turned.GetSource(), {0, 0, 0.3826835f, 0.9238795f});
        turning.Blend2(Face(turned), Face(quarter), 3, Face(pitched), 1, true);
        mReport.Floats("between two turns", turned.GetSource(), {0.21132489f, 0, 0.57735026f, 0.7886751f});
        turning.BlendNormalized(Face(turned), 3, rotations, weights, true);
        mReport.Floats("three rotations", turned.GetSource(), {0.20211016f, 0, 0.39955133f, 0.89415336f});
        turning.Negate(Face(turned), Face(quarter));
        mReport.Floats("a rotation negated", turned.GetSource(), {-0.0f, -0.0f, -kHalf, kHalf});
        turning.Clear(Face(turned));
        mReport.Floats("a rotation cleared", turned.GetSource(), {0, 0, 0, 1});
        for (Data *const data : {&a, &b, &c, &out, &still, &quarter, &pitched, &turned}) data->Release();
    }

    // ---- the mesh ----

    // A square of side 2 as two triangles, with normals and texture coordinates, one bone and a bounding triangle.
    static void BuildSquare(nGZSceneGraph::cIGeometryDataContainer &mesh)
    {
        constexpr uint32_t kPositions = 0x5b830781, kNormals = 0x3b83078b, kTexCoords = 0xbb8307ab;
        constexpr uint32_t kFloat2 = 1, kFloat3 = 2;
        static constexpr float kCorners[4][3] = {{-1, -1, 0}, {1, -1, 0}, {1, 1, 0.5f}, {-1, 1, 0.5f}};
        static constexpr float kUp[4][3] = {{0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {0, 0, 1}};
        static constexpr float kCoordinates[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
        static constexpr uint16_t kTriangles[6] = {0, 1, 2, 0, 2, 3}, kBones[1] = {0};
        const struct {
            uint32_t identity, format;
            const void *data;
            uint32_t size;
        } elements[] = {{kPositions, kFloat3, kCorners, sizeof kCorners},
                        {kNormals, kFloat3, kUp, sizeof kUp},
                        {kTexCoords, kFloat2, kCoordinates, sizeof kCoordinates}};
        mesh.AddLinkage();
        for (const auto &element : elements) {
            const uint32_t index = mesh.AddElement(element.identity, 0, element.format, 0);
            mesh.SetElementData(index, 4, element.data, element.size, nullptr, 0);
            mesh.AddLinkageElement(0, uint16_t(index));
        }
        mesh.SetLinkageReferencedSize(0, 4);
        mesh.AddGroup(2, "square", 0, -1);
        mesh.SetGroupVertexIndicesAndBones(0, kTriangles, 6, kBones, 1);
        const nGZSceneGraph::cGeometryTransform bone{{1, 2, 3}, {0, 0, 0, 1}};
        mesh.AddTransform(&bone);
        mesh.AddNamePair("morph", "square");

        auto *const bounds = nGZCompGeom::cTriangleSetShape::Create();
        bounds->AddRef();
        bounds->ShapeData()->Resize(3, 1);
        for (uint16_t i = 0; i < 3; ++i) {
            const nGZCompGeom::Vec3 corner{kCorners[i][0], kCorners[i][1], kCorners[i][2]};
            bounds->ShapeData()->SetVertex(i, &corner);
        }
        bounds->ShapeData()->SetTriangle(0, 0, 1, 2);
        void *face = nullptr;
        bounds->QueryInterface(nGZSceneGraph::cITriangleSetShape::kClassId, &face);
        mesh.SetBoundingMesh(static_cast<nGZCompGeom::cITriangleSetShape *>(face));
        bounds->Release();
    }

    void Mesh()
    {
        MeshContainer &built = NewContainer(), &read = NewContainer();
        BuildSquare(built);
        const std::string summary = gmdcsum::Summarize(built).Line();
        mReport.Equal("a square's container", summary,
                      "E3:236048ccd0212321 L1:e7a2187c0b6c5a12 G1:2a090dc66471903c T1:2920852ede1773b5 "
                      "N1:54fe5364c2c5c66f S0:cbf29ce484222325 B1:1060a5e6a7e25f1b all:8ee41a6cf8ac0033");

        MemoryOut stream;
        stream.AddRef();
        cGZPersistBinaryWriter writer;
        writer.mRefCount = 1;
        writer.WriteRoot(static_cast<nGZSceneGraph::cISGResource *>(&built), &stream, nullptr);
        Digest bytes;
        for (const uint8_t byte : stream.mBytes) bytes.Add(uint32_t(byte));
        mReport.Equal("its stream", bytes, "466:d724ddf9c3dd8544");
        mReport.Equal("the reader takes the whole stream", ReadResource(stream.mBytes, &read), true);
        mReport.Equal("the container read back is the one written", gmdcsum::Summarize(read).Line(), summary);

        // One corner's height moved in the stream: the elements' digest must tell.
        Bytes moved = stream.mBytes;
        const float half = 0.5f, more = 0.75f;
        const auto at = std::search(moved.begin(), moved.end(), reinterpret_cast<const uint8_t *>(&half),
                                    reinterpret_cast<const uint8_t *>(&half) + sizeof half);
        std::memcpy(&*at, &more, sizeof more);
        MeshContainer &other = NewContainer();
        ReadResource(moved, &other);
        const auto &positions = other.mElements[0].mData;
        float height = 0;
        std::memcpy(&height, positions.data() + (2 * 3 + 2) * sizeof(float), sizeof height);
        mReport.Float("a corner moved in the stream is read moved", height, 0.75f);
        mReport.Equal("and the summary tells", gmdcsum::Summarize(other).Line() == summary, false);
        for (MeshContainer *const container : {&built, &read, &other}) ReleaseContainer(*container);
    }

    Report &mReport;
};

} // namespace golden
