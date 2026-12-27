// nGZSceneDBAnim::cAnimResourceConst::BuildFromSource (0xa12640), phases P5-P8 (0xa1311e-0xa158f2; lanes 261120g and
// 261120i, rows AN-5g to AN-5i): one kept channel's key arrays, after its head (cAnimResourceConstBuildTargets.cpp).
//   P5 (0xa1311e-0xa1369f): a channel with uniform frames (cISharedChannelUniformFrames) is first resampled into a new
//   cubic-keys channel (made by the director, class 0x5d35d710), which then stands for the channel; then the channel's
//   cISharedChannelCubicKeys face gives the component count (the head's bits 29-31) and the components' array.
//   P6-P8 (0xa1369c-0xa158f2): each component's keys (cAnimResourceConstBuildKeyLists.cpp).
#include "sg/cAnimResourceConstBuild.h"
#include "sg/cAnimResourceConst.h"

#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "ifaces/cIChannelData.h"
#include "ifaces/cIChannelType.h"
#include "rz/StaticGetters.h"
#include "sg/AnimKeyImage.h"
#include "sg/SGUtilities.h"
#include "sg/cChannelUberSampling.h" // fenv_access on: the SSE steps follow MXCSR's rounding
#include "sg/cSharedChannelCubicKeys.h"
#include "sg/cSharedChannelUniformFrames.h"

#include <cstring>
#include <emmintrin.h>

namespace nGZSceneDBAnim {

namespace {

using build::ArraySize;

constexpr uint32_t kIID_cISharedChannelUniformFrames = 0x5b1aa57c;
constexpr uint32_t kIID_cISharedChannelCubicKeys = 0x7d35d70a;
constexpr uint32_t kCubicKeysClass = 0x5d35d710;  // cSharedChannelCubicKeys' class id
constexpr uint32_t kQuaternionType = 0x9b5b3506;  // the frames' type word of a rotation (four floats a frame)
constexpr uint32_t kEulerOrder = 0x1020100;       // QuatToEuler's order: axes 0, 1, 2
constexpr float kDegreesPerRadian = 57.29578f;    // 0xe667d0
constexpr float kBezierScale = 3.0f;              // 0xd9ff30: a Bezier control point's tangent to a Hermite one

int32_t Truncate(float x) { return _mm_cvtt_ss2si(_mm_set_ss(x)); }

// A counted interface held for the channel's step: released through its own vtable.
struct HeldKeys {
    cISharedChannelCubicKeys *object = nullptr;
    HeldKeys() = default;
    HeldKeys(const HeldKeys &) = delete;
    HeldKeys &operator=(const HeldKeys &) = delete;
    ~HeldKeys() { Reset(); }
    void Reset()
    {
        if (!object) return;
        cISharedChannelCubicKeys *const old = object;
        object = nullptr;
        old->Release();
    }
};
// The channel's cISharedChannelUniformFrames face: released through its virtual base (cISharedChannel).
struct HeldFrames {
    cISharedChannelUniformFrames *object = nullptr;
    HeldFrames() = default;
    HeldFrames(const HeldFrames &) = delete;
    HeldFrames &operator=(const HeldFrames &) = delete;
    ~HeldFrames()
    {
        if (object) object->Release();
    }
};

// P5's resampling of uniform frames into `keys` (the director's new cubic keys): a key per frame and component at the
// frame's time (frame * step, truncated to whole units). A rotation's four floats become Euler angles in degrees, kept
// as they are; any other channel's keys get Bezier tangents (3x the neighbour differences within the whole runs of
// three keys, 1x past them) and then two keys of every three dropped, leaving each run's ends.
void Resample(cISharedChannelUniformFrames *frames, cISharedChannelCubicKeys **keys)
{
    const int32_t count = frames->Count();
    const float step = frames->FrameMilliseconds();
    int32_t components = 0;
    cIGZCOM *const com = GZCOM();
    // (the original releases the keys held first: none here)
    void *rawMade = nullptr;
    com->GetClassObject(kCubicKeysClass, kIID_cISharedChannelCubicKeys, &rawMade);
    auto *const made = static_cast<cISharedChannelCubicKeys *>(rawMade);
    *keys = made;
    if (count > 0) {
        auto *const first = As<ifaces::cIChannelData>(frames->FrameAt(0));
        components = first->GetType()->KeyChannelCount();
        const uint32_t type = frames->ChannelTypeId();
        made->SetTarget(first->GetType(), type);
        // Slot 39 (SetReplacesBase) is typed as bool in cSharedChannelCubicKeys.h, but the original binary passes
        // the raw uint8_t byte from GetFlag() (e.g. 0xdf in anim_res_build seed 13) without normalizing to 0/1.
        void *const *keysVtable = nullptr;
        std::memcpy(&keysVtable, made, sizeof(keysVtable));
        using SetFlagByteFn = void(__thiscall *)(cISharedChannelCubicKeys *, uint8_t);
        reinterpret_cast<SetFlagByteFn>(keysVtable[39])(made, first->GetFlag());
        for (int32_t c = 0; c < components; ++c) made->ReserveKeys(count, c);
    }

    if (frames->ChannelTypeId() == kQuaternionType) {
        for (int32_t f = 0; f < count; ++f) {
            auto *const frame = As<ifaces::cIChannelData>(frames->FrameAt(f));
            float q[4];
            for (int32_t i = 0; i < 4; ++i) q[i] = frame->GetValue(i);
            float euler[4]; // (QuatToEuler stores the order in the fourth float)
            nGZSceneGraph::QuatToEuler(euler, q, kEulerOrder);
            if (components <= 0) continue;
            const float time = static_cast<float>(Truncate(static_cast<float>(f) * step));
            for (int32_t c = 0; c < components; ++c) made->AddKey(time, euler[c] * kDegreesPerRadian, 0.0f, 0.0f, c, true);
        }
        return;
    }

    for (int32_t f = 0; f < count; ++f) {
        auto *const frame = As<ifaces::cIChannelData>(frames->FrameAt(f));
        if (components <= 0) continue;
        const float time = static_cast<float>(Truncate(static_cast<float>(f) * step));
        for (int32_t c = 0; c < components; ++c) made->AddKey(time, frame->GetValue(c), 0.0f, 0.0f, c, true);
    }
    // the keys in whole runs of three (each run's last key the next's first): `thirds` keys past the first
    const int32_t last = static_cast<int32_t>(static_cast<uint32_t>(count) - 1u);
    const int32_t thirds = last / 3 * 3;
    for (int32_t c = 0; c < components; ++c) {
        for (int32_t i = 0; i < count; ++i) {
            const float value = made->KeyValue(i, c);
            if (i != 0) {
                const float prev = made->KeyValue(i - 1, c);
                float tangent = value - prev;
                if (i - 1 <= thirds - 1) tangent *= kBezierScale;
                made->SetKeyInTangent(tangent, i, c);
            }
            if (i < last) {
                const float next = made->KeyValue(i + 1, c);
                float tangent = next - value;
                if (i < thirds - 1) tangent *= kBezierScale;
                made->SetKeyOutTangent(tangent, i, c);
            }
        }
    }
    // each run's two inner keys erased, from the last run back
    for (int32_t c = 0; c < components; ++c) {
        if (thirds == 0) continue;
        int32_t inner = thirds - 2;
        uint32_t runs = static_cast<uint32_t>(thirds - 1) / 3u + 1u;
        do {
            made->EraseKey(inner + 1, c);
            made->EraseKey(inner, c);
            inner -= 3;
        } while (--runs);
    }
}

} // namespace

void cAnimResourceConst::BuildChannelKeys(void *&channel, uint8_t *out, float sourceLength, uint32_t channelType)
{
    auto *const head = reinterpret_cast<image::ElementV6 *>(out);
    HeldKeys keys;     // [-0x4c]
    HeldFrames frames; // [-0x8c]
    void *rawFrames = nullptr;
    if (static_cast<cISharedChannel *>(channel)->QueryInterface(kIID_cISharedChannelUniformFrames, &rawFrames)) {
        frames.object = static_cast<cISharedChannelUniformFrames *>(rawFrames);
        Resample(frames.object, &keys.object);
        // the new keys stand for the channel from here (the step's reference moves to them)
        if (keys.object != channel) {
            auto *const old = static_cast<cISharedChannel *>(channel);
            if (keys.object) keys.object->AddRef();
            channel = keys.object;
            if (old) old->Release();
        }
    }
    keys.Reset();
    void *rawKeys = nullptr;
    if (!static_cast<cISharedChannel *>(channel)->QueryInterface(kIID_cISharedChannelCubicKeys, &rawKeys)) return;
    keys.object = static_cast<cISharedChannelCubicKeys *>(rawKeys);

    const int32_t components = keys.object->GetTarget()->KeyChannelCount();
    head->flags = (head->flags & 0x1fffffffu) | static_cast<uint32_t>(components) << 29;
    const uint8_t keysFlag = keys.object->HasSteps();
    head->components = new image::Component[static_cast<uint32_t>(components)];
    if (components <= 0) return;
    uint32_t frameCount, minKeys;
    build::ResampleCounts(sourceLength, frameCount, minKeys);
    for (int32_t c = 0; c < components; ++c)
        build::BuildComponentKeys(channel, keys.object, c, reinterpret_cast<uint8_t *>(head->components + c),
                                  sourceLength, channelType, keysFlag, frameCount, minKeys);
}

} // namespace nGZSceneDBAnim
