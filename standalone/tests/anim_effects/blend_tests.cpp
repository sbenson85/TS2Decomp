// Blending of channel values: the float, vector and rotation strategies, cross fades and channel data.
#include "tests/anim_effects/support.h"

#include "sg/cChannelData.h"
#include "sg/cChannelStrategy.h"
#include "sg/cChannelStrategyQ.h"
#include "sg/cChannelType.h"

namespace golden {
namespace {

using namespace nGZSceneDBAnim;
using fxtest::Near;
using fxtest::NearAll;

constexpr float kHalf = 0.70710678f;

struct Value {
    cIChannelData *data = nullptr;
    Value(cIChannelType *type, std::initializer_list<float> values = {})
    {
        void *face = nullptr;
        cChannelData::Create()->QueryInterface(cIChannelData::kIid, &face);
        data = static_cast<cIChannelData *>(face);
        data->SetType(type);
        if (values.size()) data->SetValues(values.begin());
    }
    ~Value() { data->Release(); }
    ifaces::cIChannelData *Face() const { return reinterpret_cast<ifaces::cIChannelData *>(data); }
    const float *Get() const { return data->GetSource(); }
};

struct Strategy {
    cIChannelStrategy *strategy = nullptr;
    explicit Strategy(void *unknown)
    {
        void *face = nullptr;
        static_cast<cIGZUnknown *>(unknown)->QueryInterface(cIChannelStrategy::kIid, &face);
        strategy = static_cast<cIChannelStrategy *>(face);
    }
    cIChannelStrategy *operator->() const { return strategy; }
};

void ChannelDataBasics(Test &test)
{
    Value value(cChannelTypeF3::Instance(), {1, 2, 3});
    test.Equal("components", cChannelTypeF3::Instance()->Count(), 3u);
    test.Equal("bytes", cChannelTypeF3::Instance()->ByteSize(), 12u);
    test.Equal("rotation floats", cChannelTypeQ::Instance()->Count(), 4u);
    test.Equal("rotation key channels", cChannelTypeQ::Instance()->KeyChannelCount(), 3);
    value.data->SetValue(9, 1);
    test.Equal("set value", value.data->GetValue(1), 9.0f);
    test.Equal("others kept", value.data->GetValue(2), 3.0f);
    test.True("type kept", value.data->GetType() == static_cast<cIChannelType *>(cChannelTypeF3::Instance()));
}

void ScalarCrossFade(Test &test)
{
    cIChannelType *const type = cChannelTypeF1::Instance();
    Value from(type, {10}), to(type, {20}), out(type);
    Strategy plain(cChannelStrategy::InstanceUnknown());
    for (int step = 0; step <= 4; ++step) {
        const float t = float(step) / 4;
        plain->Blend2(out.Face(), from.Face(), 1 - t, to.Face(), t, false);
        test.Equal("ramp step " + std::to_string(step), out.Get()[0], 10 + 10 * t);
    }
}

void VectorWeights(Test &test)
{
    cIChannelType *const type = cChannelTypeF3::Instance();
    Value a(type, {4, 0, -4}), b(type, {0, 8, 4}), out(type);
    Strategy plain(cChannelStrategy::InstanceUnknown());
    plain->Blend2(out.Face(), a.Face(), 0.75f, b.Face(), 0.25f, false);
    NearAll(test, "three quarters", out.Get(), {3, 2, -2});
    plain->Blend2(out.Face(), a.Face(), 3, b.Face(), 1, true);
    NearAll(test, "normalised", out.Get(), {3, 2, -2});
    plain->Blend2(out.Face(), a.Face(), 1, b.Face(), 1, false);
    NearAll(test, "additive", out.Get(), {4, 8, 0});
}

void VectorLayers(Test &test)
{
    cIChannelType *const type = cChannelTypeF3::Instance();
    Value base(type, {1, 1, 1}), arm(type, {2, 0, 0}), head(type, {0, 3, 0}), out(type);
    ifaces::cIChannelData *const sources[] = {base.Face(), arm.Face(), head.Face()};
    Strategy plain(cChannelStrategy::InstanceUnknown());
    const float all[] = {1, 1, 1}, masked[] = {1, 0, 1};
    plain->Blend(out.Face(), 3, sources, all);
    NearAll(test, "every layer", out.Get(), {3, 4, 1});
    plain->Blend(out.Face(), 3, sources, masked);
    NearAll(test, "a layer masked by weight 0", out.Get(), {1, 4, 1});
    plain->BlendNormalized(out.Face(), 3, sources, masked, true);
    NearAll(test, "average of the unmasked", out.Get(), {0.5f, 2, 0.5f});
}

void VectorNegateAndClear(Test &test)
{
    cIChannelType *const type = cChannelTypeF3::Instance();
    Value in(type, {1, -2, 3}), out(type, {7, 7, 7});
    Strategy plain(cChannelStrategy::InstanceUnknown());
    plain->Negate(out.Face(), in.Face());
    NearAll(test, "negated", out.Get(), {-1, 2, -3});
    plain->Clear(out.Face());
    NearAll(test, "cleared", out.Get(), {0, 0, 0});
}

void RotationCrossFade(Test &test)
{
    cIChannelType *const type = cChannelTypeQ::Instance();
    Value still(type, {0, 0, 0, 1}), quarter(type, {0, 0, kHalf, kHalf}), out(type);
    Strategy turning(cChannelStrategyQ::InstanceUnknown());
    turning->Blend2(out.Face(), still.Face(), 1, quarter.Face(), 0, false);
    NearAll(test, "start", out.Get(), {0, 0, 0, 1});
    turning->Blend2(out.Face(), still.Face(), 0.5f, quarter.Face(), 0.5f, false);
    NearAll(test, "half way is an eighth turn", out.Get(), {0, 0, 0.3826834f, 0.9238795f});
    turning->Blend2(out.Face(), still.Face(), 0, quarter.Face(), 1, false);
    NearAll(test, "end", out.Get(), {0, 0, kHalf, kHalf});
}

void RotationMixKeepsUnit(Test &test)
{
    cIChannelType *const type = cChannelTypeQ::Instance();
    Value a(type, {kHalf, 0, 0, kHalf}), b(type, {0, kHalf, 0, kHalf}), c(type, {0, 0, kHalf, kHalf}), out(type);
    ifaces::cIChannelData *const sources[] = {a.Face(), b.Face(), c.Face()};
    const float weights[] = {1, 1, 1};
    Strategy turning(cChannelStrategyQ::InstanceUnknown());
    turning->BlendNormalized(out.Face(), 3, sources, weights, true);
    const float *const q = out.Get();
    Near(test, "length", q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3], 1);
    // Slerped in turn (b at a half, then c at a third), so the last source's axis differs from the first two, which
    // are alike: by hand, sin(36.49)/sin(54.74) of the halfway rotation and sin(18.25)/sin(54.74) of c.
    Near(test, "x and y alike", q[0], q[1]);
    Near(test, "x", q[0], 0.297344f, 1e-4);
    Near(test, "z", q[2], 0.271139f, 1e-4);
    Near(test, "w", q[3], 0.865827f, 1e-4);
}

void RotationNegateAndClear(Test &test)
{
    cIChannelType *const type = cChannelTypeQ::Instance();
    Value quarter(type, {0, 0, kHalf, kHalf}), out(type);
    Strategy turning(cChannelStrategyQ::InstanceUnknown());
    turning->Negate(out.Face(), quarter.Face());
    NearAll(test, "negated", out.Get(), {-0.0f, -0.0f, -kHalf, kHalf});
    turning->Clear(out.Face());
    NearAll(test, "identity", out.Get(), {0, 0, 0, 1});
}

} // namespace

Area BlendingTests()
{
    return {"blending",
            {{"channel types and data", ChannelDataBasics},
             {"scalar cross-fade ramp", ScalarCrossFade},
             {"vector two-source weights", VectorWeights},
             {"vector layers and masking by weight", VectorLayers},
             {"vector negate and clear", VectorNegateAndClear},
             {"rotation cross-fade", RotationCrossFade},
             {"rotation three-source mix", RotationMixKeepsUnit},
             {"rotation negate and clear", RotationNegateAndClear}}};
}

} // namespace golden
