// Animation resources: the packed form read by our reader and evaluated, written back and read again; the editable
// resource with its cubic key channels, and the packed image built from it.
#include "tests/anim_effects/support.h"

#include "sg/cStringPool.h" // used by the header below

#include "tests/world/scenegraph_suite.h"

#include "sg/cAnimResource.h"
#include "sg/cAnimTarget.h"
#include "sg/cEventKey.h"
#include "sg/cSharedChannelCubicKeys.h"

#include <algorithm>
#include <cstring>

namespace golden {

void RegisterAnimationClasses() { lotworld::RegisterClasses(SceneGraphClasses()); }

namespace {

using namespace nGZSceneDBAnim;
using fxtest::Near;
using fxtest::NearAll;
using Curve = PackedAnimation::Curve;
using Data = cIChannelData;

constexpr uint16_t kSlope = 18 << 10 | 512; // a packed tangent of 1/16 a tick

PackedAnimation Walk()
{
    PackedAnimation walk;
    walk.name = "walk";
    walk.channels = {
        {"root", PackedAnimation::kVector,
         {Curve::Floats({{0, 0}, {100, 8}}), Curve::Floats({{0, 2.5f}}),
          Curve::Floats({{10, -4}, {20, 4}, {90, 4}})}},
        {"head", PackedAnimation::kRotation,
         {Curve::Angles({0}), Curve::Angles({0}), Curve::Angles({0, 3840, 7680, 11520})}}, // 0, 30, 60, 90 degrees
        {"blink", PackedAnimation::kFloat, {Curve::Small({{10, -1}, {20, 1.5f, 0, kSlope}, {90, 0.25f}})}},
    };
    walk.events = {{5, 3, "plant=left"}, {50, 7, "plant=right"}, {50, 9, "sound=step"}};
    return walk;
}

// A read resource and the things the tests ask it through, released at the end.
struct Loaded {
    nGZSceneGraph::cISGResource *resource;
    cIAnimResourceConst *anim = nullptr;
    Data *data = nullptr;
    bool read;

    explicit Loaded(const Bytes &stream)
        : resource(static_cast<nGZSceneGraph::cISGResource *>(cAnimResourceConst::Create()))
    {
        nGZSceneGraph::cStringPool::Instance()->Init();
        void *face = nullptr;
        resource->QueryInterface(cAnimResourceConst::kIid, &face);
        anim = static_cast<cIAnimResourceConst *>(face);
        read = ReadResource(stream, resource);
        void *dataFace = nullptr;
        cChannelData::Create()->QueryInterface(Data::kIid, &dataFace);
        data = static_cast<Data *>(dataFace);
    }
    ~Loaded()
    {
        data->Release();
        anim->Release();
    }
    cIAnimTarget &Body() { return *animsum::TargetAt(*anim, 0); }
    std::vector<float> At(uint32_t channel, float time)
    {
        int32_t ids[animsum::kMaxKeyChannels] = {};
        bool done = false;
        return animsum::Compose(*animsum::ChannelAt(Body(), channel), *data, time, ids, &done);
    }
    // Every channel at the given ticks, as one list.
    std::vector<float> Samples(const std::vector<float> &ticks)
    {
        std::vector<float> all;
        for (uint32_t c = 0; c < Body().ChannelsCount(); ++c)
            for (const float tick : ticks)
                for (const float value : At(c, tick)) all.push_back(value);
        return all;
    }
};

std::vector<float> HalfTicks()
{
    std::vector<float> ticks;
    for (int i = -4; i <= 220; ++i) ticks.push_back(float(i) / 2);
    return ticks;
}

bool SameBits(const std::vector<float> &a, const std::vector<float> &b)
{
    return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0;
}

void HeaderFields(Test &test)
{
    Loaded walk(Walk().Stream());
    test.True("the whole stream is read", walk.read);
    test.Equal("name", std::string(walk.anim->NameText()), "walk");
    test.Equal("length", walk.anim->Length(), 100.0f);
    test.Equal("rate", walk.anim->Rate(), 30.0f);
    test.Equal("turn angle", walk.anim->TurnAngle(), 1.5f);
    test.Equal("targets", walk.anim->TargetCount(), 1u);
    test.Equal("target name", std::string(walk.Body().NameText()), "body");
    test.Equal("channels", walk.Body().ChannelsCount(), 3u);
    test.Equal("chains", walk.Body().ChainsCount(), 1u);
    test.True("the chain has its strategy", walk.Body().ChainsAtConst(0)->GetRef() != nullptr);
}

void VectorKeys(Test &test)
{
    Loaded walk(Walk().Stream());
    NearAll(test, "start", walk.At(0, 0).data(), {0, 2.5f, -4});
    NearAll(test, "first z key", walk.At(0, 10).data(), {0.224f, 2.5f, -4});
    NearAll(test, "between z keys", walk.At(0, 15).data(), {0.486f, 2.5f, 0});
    NearAll(test, "midpoint", walk.At(0, 50).data(), {4, 2.5f, 4});
    NearAll(test, "end", walk.At(0, 100).data(), {8, 2.5f, 4});
}

void ClampingOutsideTheKeys(Test &test)
{
    Loaded walk(Walk().Stream());
    test.True("before the first tick", SameBits(walk.At(0, -20), walk.At(0, 0)));
    test.True("past the length", SameBits(walk.At(0, 250), walk.At(0, 100)));
    test.Equal("blink before its first key", walk.At(2, 0)[0], -1.0f);
    test.Equal("blink after its last key", walk.At(2, 99)[0], 0.25f);
}

void AngleChannel(Test &test)
{
    Loaded walk(Walk().Stream());
    // Angle keys lie 100/3 ticks apart; a rotation about z by a degrees is (0, 0, sin a/2, cos a/2).
    NearAll(test, "start", walk.At(1, 0).data(), {0, 0, 0, 1});
    NearAll(test, "second key", walk.At(1, 100.0f / 3).data(), {0, 0, 0.2588190f, 0.9659258f}, 2e-4);
    NearAll(test, "third key", walk.At(1, 200.0f / 3).data(), {0, 0, 0.5f, 0.8660254f}, 2e-4);
    NearAll(test, "last key", walk.At(1, 100).data(), {0, 0, 0.7071068f, 0.7071068f}, 2e-4);
}

void RotationsStayUnit(Test &test)
{
    Loaded walk(Walk().Stream());
    double worst = 0, previous = -1;
    int backwards = 0;
    for (const float tick : HalfTicks()) {
        const std::vector<float> q = walk.At(1, tick);
        const double length = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
        worst = (std::max)(worst, std::fabs(length - 1));
        if (double(q[2]) < previous - 1e-5) ++backwards;
        previous = q[2];
    }
    Near(test, "largest length error", worst, 0, 1e-5);
    test.Equal("the turn never goes back", backwards, 0);
}

void ScalarChannel(Test &test)
{
    Loaded walk(Walk().Stream());
    test.Equal("on the first key", walk.At(2, 10)[0], -1.0f);
    test.Equal("on the second key", walk.At(2, 20)[0], 1.5f);
    test.Equal("on the last key", walk.At(2, 90)[0], 0.25f);
    Near(test, "between flat keys", walk.At(2, 15)[0], 0.25);
}

void SamplingOrder(Test &test)
{
    Loaded walk(Walk().Stream());
    const std::vector<float> forward = HalfTicks();
    for (uint32_t c = 0; c < 3; ++c) {
        cISharedChannel &channel = *animsum::ChannelAt(walk.Body(), c);
        int32_t ids[animsum::kMaxKeyChannels] = {};
        bool done = false;
        std::vector<float> ahead, fresh;
        std::vector<std::vector<float>> back;
        for (const float tick : forward) {
            const auto v = animsum::Compose(channel, *walk.data, tick, ids, &done);
            ahead.insert(ahead.end(), v.begin(), v.end());
            const auto w = walk.At(c, tick);
            fresh.insert(fresh.end(), w.begin(), w.end());
        }
        for (auto it = forward.rbegin(); it != forward.rend(); ++it)
            back.push_back(animsum::Compose(channel, *walk.data, *it, ids, &done));
        std::vector<float> behind;
        for (auto it = back.rbegin(); it != back.rend(); ++it) behind.insert(behind.end(), it->begin(), it->end());
        test.True("kept cursor as a fresh one, channel " + std::to_string(c), SameBits(ahead, fresh));
        test.True("backwards as forwards, channel " + std::to_string(c), SameBits(behind, fresh));
    }
}

void EventsOfTheResource(Test &test)
{
    Loaded walk(Walk().Stream());
    auto &events = *static_cast<cIEventChannel *>(walk.anim->EventChannelConst());
    const auto name = [&](uint32_t i) { return std::string(static_cast<cIEventKey *>(events.GetAt(i))->GetName()); };
    test.Equal("count", events.Count(), 3u);
    test.Equal("first", name(0), "plant=left");
    test.Equal("after 5", name(events.FirstAfter(5, 0)), "plant=right");
    test.Equal("at or after 5", name(events.FirstAtOrAfter(5, 0)), "plant=left");
    test.Equal("value of the last", static_cast<cIEventKey *>(events.GetAt(2))->GetValue(), 9);
}

void WrittenAndReadAgain(Test &test)
{
    Loaded walk(Walk().Stream());
    MemoryOut stream;
    stream.AddRef();
    cGZPersistBinaryWriter writer;
    writer.mRefCount = 1;
    writer.WriteRoot(walk.resource, &stream, nullptr);
    Loaded again(stream.mBytes);
    test.True("the whole stream is read", again.read);
    test.Equal("name", std::string(again.anim->NameText()), "walk");
    test.Equal("summary", animsum::Summarize(*again.anim, *again.data).Line(),
               animsum::Summarize(*walk.anim, *walk.data).Line());
    test.True("every sample bit for bit", SameBits(again.Samples(HalfTicks()), walk.Samples(HalfTicks())));
}

void AChangedKeyShows(Test &test)
{
    PackedAnimation other = Walk();
    other.channels[0].curves[0] = Curve::Floats({{0, 0}, {100, 9}});
    Loaded walk(Walk().Stream()), moved(other.Stream());
    test.True("samples differ", !SameBits(walk.Samples({50}), moved.Samples({50})));
    test.Equal("the moved key", moved.At(0, 100)[0], 9.0f);
}

// ---- the editable form ----

struct Channel {
    cISharedChannelCubicKeys *keys = cSharedChannelCubicKeys::Create();
    explicit Channel(cIChannelType *type)
    {
        keys->AddRef();
        keys->SetTarget(type, 0);
    }
    ~Channel() { keys->Release(); }
    float Value(float time, uint32_t component = 0)
    {
        int32_t index = 0;
        float out = -1234;
        keys->Evaluate(time, &index, component, &out);
        return out;
    }
};

void LinearKeys(Test &test)
{
    Channel c(cChannelTypeF1::Instance());
    // Tangents equal to the key step make the cubic a straight line.
    c.keys->AddKey(0, 0, 10, 10, 0, false);
    c.keys->AddKey(10, 10, 10, 10, 0, false);
    test.Equal("keys", c.keys->KeyCount(0), 2);
    test.Equal("duration", c.keys->Duration(), 10.0f);
    Near(test, "quarter", c.Value(2.5f), 2.5);
    Near(test, "midpoint", c.Value(5), 5);
    test.Equal("at the end", c.Value(10), 10.0f);
    test.Equal("before", c.Value(-5), 0.0f);
    test.Equal("after", c.Value(25), 10.0f);
}

void CubicShape(Test &test)
{
    Channel c(cChannelTypeF1::Instance());
    c.keys->AddKey(0, 0, 0, 0, 0, false);
    c.keys->AddKey(10, 8, 0, 0, 0, false);
    Near(test, "quarter of a smooth step", c.Value(2.5f), 1.25);
    int32_t index = 0;
    float value = 0, slope = 0;
    test.True("inside the keys", c.keys->Hermite(5, &index, 0, &value, &slope));
    Near(test, "value", value, 4);
    Near(test, "slope per key step", slope, 12);
}

void KeyEditing(Test &test)
{
    Channel c(cChannelTypeF1::Instance());
    c.keys->AddKey(0, 1, 0, 0, 0, false);
    c.keys->AddKey(30, 4, 0, 0, 0, false);
    c.keys->InsertKey(10, 2, 0, 0, 0, false);
    test.Equal("inserted in order", c.keys->KeyTime(1, 0), 10.0f);
    test.Equal("find before the start", c.keys->FindKey(-1, 0, 0), -1);
    test.Equal("find inside", c.keys->FindKey(15, 0, 0), 1);
    c.keys->SetKeyValue(7, 1, 0);
    test.Equal("new value", c.keys->KeyValue(1, 0), 7.0f);
    c.keys->EraseKey(1, 0);
    test.Equal("after erasing", c.keys->KeyCount(0), 2);
    c.keys->ClearAllKeys();
    test.Equal("after clearing", c.keys->KeyCount(0), 0);
}

// An editable resource with one target and a three component channel along straight lines.
struct Editable {
    cIAnimResource *source = nullptr;

    Editable()
    {
        nGZSceneGraph::cStringPool::Instance()->Init();
        void *face = nullptr;
        static_cast<nGZSceneGraph::cISGResource *>(cAnimResource::Create())->QueryInterface(cAnimResource::kIid, &face);
        source = static_cast<cIAnimResource *>(face);
        source->SetResourceName("slide");
        source->SetKind(1);
        source->SetRate(30);
        source->SetLength(40);
        cIAnimTarget *const target = cAnimTarget::Create();
        target->AddRef();
        target->SetName("body");
        target->SetKind(1);
        Channel c(cChannelTypeF3::Instance());
        c.keys->SetName("root");
        for (uint32_t i = 0; i < 3; ++i) {
            const float rise = 4.0f * float(i + 1);
            c.keys->AddKey(0, 0, rise, rise, i, false);
            c.keys->AddKey(20, rise, rise, rise, i, false);
        }
        target->AddChannel(c.keys);
        source->AddTarget(target);
        target->Release();
    }
    ~Editable() { source->Release(); }

    // The packed image built from it, written to a stream.
    Bytes Build(bool &ok)
    {
        auto *const resource = static_cast<nGZSceneGraph::cISGResource *>(cAnimResourceConst::Create());
        void *face = nullptr;
        resource->QueryInterface(cAnimResourceConst::kIid, &face);
        auto *const built = static_cast<cIAnimResourceConst *>(face);
        ok = built->BuildFromSource(source, 0, nullptr);
        MemoryOut out;
        out.AddRef();
        cGZPersistBinaryWriter writer;
        writer.mRefCount = 1;
        writer.WriteRoot(resource, &out, nullptr);
        built->Release();
        return out.mBytes;
    }
};

void EditableResource(Test &test)
{
    Editable slide;
    test.Equal("length", slide.source->Length(), 40.0f);
    test.Equal("targets", slide.source->TargetCount(), 1u);
    auto *const target = reinterpret_cast<cIAnimTarget *>(slide.source->GetTarget(0));
    test.Equal("target name", std::string(target->NameText()), "body");
    test.Equal("channels", target->ChannelsCount(), 1u);
    test.True("found by name", target->FindChannelByName("root", target->ChannelsAt(0)->ChannelTypeId()) ==
                                   target->ChannelsAt(0));
    slide.source->RemoveTarget(0);
    test.Equal("after removing", slide.source->TargetCount(), 0u);
}

void BuiltImage(Test &test)
{
    Editable slide;
    bool ok = false;
    const Bytes stream = slide.Build(ok);
    test.True("built", ok);
    Loaded loaded(stream);
    test.True("read", loaded.read);
    test.Equal("name", std::string(loaded.anim->NameText()), "slide");
    test.Equal("length", loaded.anim->Length(), 40.0f);
    test.Equal("targets", loaded.anim->TargetCount(), 1u);
    test.Equal("channels", loaded.Body().ChannelsCount(), 1u);
    NearAll(test, "start", loaded.At(0, 0).data(), {0, 0, 0}, 0.01);
    NearAll(test, "midpoint", loaded.At(0, 10).data(), {2, 4, 6}, 0.01);
    NearAll(test, "end", loaded.At(0, 20).data(), {4, 8, 12}, 0.01);
    NearAll(test, "held", loaded.At(0, 35).data(), {4, 8, 12}, 0.01);
}

} // namespace

Area AnimationTests()
{
    return {"animation",
            {{"packed header, target and chain", HeaderFields},
             {"vector keys at and between keys", VectorKeys},
             {"clamping outside the keys", ClampingOutsideTheKeys},
             {"angle channel to quaternion", AngleChannel},
             {"rotations stay unit and monotonic", RotationsStayUnit},
             {"scalar channel keys", ScalarChannel},
             {"sampling forwards and backwards", SamplingOrder},
             {"the resource's event track", EventsOfTheResource},
             {"write, read and evaluate again", WrittenAndReadAgain},
             {"a changed key changes the samples", AChangedKeyShows},
             {"editable linear keys and clamping", LinearKeys},
             {"editable cubic and its slope", CubicShape},
             {"editing keys", KeyEditing},
             {"editable resource and targets", EditableResource},
             {"packed image built from the editable resource", BuiltImage}}};
}

} // namespace golden
