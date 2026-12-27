// nGZSceneDBAnim::cAnimResourceConst's binary Write (lane 261120e, rows AN-5e and AN-5f): the secondary's slot 5 behind
// the image's vtordisp thunk 0xa17890; `this` is the object + 0x58. It writes the type record, cSGResource's part, the
// image size and then the loaded key image (sg/AnimKeyImage.h) field by field in ReadImage's section order, each
// section's fields re-read from the object's pointers after every writer call. RVAs are 1.18.0.187.
//
// A writer that answers kLabelIid (the text writer) gets labels too: a record's and an element's name before their
// fields, a component's index, its tangent and fixed-point names, and each key's decoded value and tangents. The label
// texts themselves are formatted into local strings and dropped (kept: they allocate for long texts).
#include "sg/cAnimResourceConst.h"

#include "gz/cIGZUnknown.h"
#include "ifaces/cIGZPersistWriter.h"
#include "rz/RZAutoRef.h"
#include "rz/cRZString.h"
#include "sg/SGLocalString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cIKStrategy.h"
#include "sg/cSGResource.h"
#include "sg/cSharedChannelCubicKeysConstProxy4.h"

#include <cstring>
#include <string>

namespace nGZSceneDBAnim {

namespace {

using Writer = ifaces::cIGZPersistWriter;

constexpr uint32_t kLabelIid = 0x3b0ab2b4;  // what the writer is asked for: answered, it gets the labels
constexpr uint32_t kMarker = 0x11ba05f0;    // the word written around each entry's fields
constexpr uint8_t kImageVersion = 7;        // stored in the header's byte +7 before writing
constexpr uint32_t kRecordStride = sizeof(image::ChannelRecord);
constexpr uint32_t kElementStride = sizeof(image::ElementV6);
constexpr uint32_t kChainStride = 0x46;           // cIKChainConstProxy in the image
constexpr uint32_t kChainObjectOffset = 0x16;     // its counted object (unaligned)
constexpr uint32_t kChainTargetCountOffset = 0xa; // its target count (word)
constexpr uint32_t kChainTargetsOffset = 0x42;    // its first IK target
constexpr uint32_t kTargetStride = 0x2b;          // cIKTargetConstProxy in the image
constexpr uint32_t kEventKeyStride = 0xe;         // cEventKeyConst in the image
constexpr uint32_t kComponentCountShift = 29;     // an element's flags bits 29-31
constexpr uint32_t kComponentMask = 0xe0000000;
constexpr uint32_t kWideMask = 0x1c0000;          // desc bits 18-20 ...
constexpr uint32_t kWideType = 0x100000;          // ... at 4: the keys with a float (32 FloatingPoint)

// The labels (formatted, then dropped) and the names handed to WriteNamedBytes (not written).
constexpr char kRecordLabel[] = "AnimTarget[%d]";
constexpr char kElementLabel[] = "SharedChannel[%d]";
constexpr char kComponentLabel[] = "Component[%d]";
constexpr char kKeyLabel[] = "CubicKeys(%d,%d)";
constexpr char kSkeletonTag[] = "mSkeletonTag";
constexpr char kStringName[] = "mString";
constexpr char kRecordNames[] = "AnimTarget.mTargetTagBuffer";
constexpr char kElementNames[] = "SharedChannelCubicKeys.mNameBuffer";

// A component's tangent kind (desc bits 16-17) and key format (bits 18-20, bit 17 picking the wider fixed point).
const char *TangentText(uint32_t kind)
{
    switch (kind) {
    case 0: return "Baked Tangents";
    case 1: return "Continuous Tangents";
    case 2: return "Discontinuous Tangents";
    default: return nullptr;
    }
}

const char *FormatText(uint32_t desc)
{
    const bool wider = (desc & 0x30000) != 0;
    switch ((desc >> 18) & 7) {
    case 0: return wider ? "9.7 FixedPoint" : "8.7 FixedPoint";
    case 1: return wider ? "5.11 FixedPoint" : "5.10 FixedPoint";
    case 3: return wider ? "3.13 FixedPoint" : "3.12 FixedPoint";
    case 4: return "32 FloatingPoint";
    default: return nullptr;
    }
}

template <typename T> T Load(const void *p)
{
    T value;
    std::memcpy(&value, p, sizeof(T));
    return value;
}

// The signed remainder the original pads each string block with.
int32_t Remainder4(uint32_t sum) { return static_cast<int32_t>(sum) % 4; }

void Pad(Writer *writer, int32_t count)
{
    for (int32_t i = 0; i < count; ++i) writer->SetByte(static_cast<uint32_t>(i));
}

void Mark(Writer *writer) { writer->SetUint32(kMarker); }

// A component's label: its index formatted and dropped, then the index as a word.
void LabelComponent(Writer *writer, uint32_t k)
{
    nTSSG::SGLocalString label;
    label.value.Sprintf(kComponentLabel, k);
    writer->SetSint32(static_cast<int32_t>(k));
}

// A label built from the key's base label and a suffix (the original concatenates into a temporary first).
struct SuffixedLabel {
    nTSSG::SGLocalString label;
    SuffixedLabel(const nTSSG::SGLocalString &base, const char *suffix) : SuffixedLabel(base.value.mString + suffix) {}
    explicit SuffixedLabel(const std::string &joined) : label(joined.data(), joined.size()) {}
};

// The decoded floats of one key format's branch. ORIGINAL-BUG: DecodeKey stores nothing for the types without keys
// (desc bits 18-20 at 2, 5, 6 or 7), so the original writes whatever an earlier decode in the same branch left in its
// three locals (stack contents before the first). Ours keeps them per branch across the whole call, from 0.
struct Decoded {
    float value = 0.0f;
    float tangentIn = 0.0f;
    float tangentOut = 0.0f;
};

// A key's label: decoded through DecodeKey (type desc bits 16-20), then "CubicKeys(i,k)" and its four suffixed copies
// built, then the ticks, the value and both tangents.
void LabelKey(Writer *writer, image::ElementV6 *element, uint32_t k, uint32_t i, Decoded *floats)
{
    const image::Component *const component = element->components + k;
    const uint32_t desc = component->desc;
    const uint8_t type = static_cast<uint8_t>((((desc >> 18) & 7) << 2) | ((desc >> 16) & 3));
    const float ticks =
        Proxy4DecodeKey(type, component, i, &floats->value, &floats->tangentIn, &floats->tangentOut);
    nTSSG::SGLocalString base;
    base.value.Sprintf(kKeyLabel, i, k);
    SuffixedLabel ticksLabel(base, ".Ticks");
    SuffixedLabel dataLabel(base, ".Data");
    SuffixedLabel inLabel(base, ".InTangent");
    SuffixedLabel outLabel(base, ".OutTangent");
    writer->SetFloat32(ticks);
    writer->SetFloat32(floats->value);
    writer->SetFloat32(floats->tangentIn);
    writer->SetFloat32(floats->tangentOut);
}

// A release whose frame state terminates if it throws (the original's normal-path releases).
uint32_t ReleaseOrTerminate(cIGZUnknown *held) noexcept { return held->Release(); }

void ReleaseOnUnwind(void *held) noexcept
{
    RZAutoRef holder{held};
    holder.ReleaseUnguarded();
}

} // namespace

const uint8_t *cAnimResourceConst::ImageHeaderBytes() const
{
    return reinterpret_cast<const uint8_t *>(mHeader);
}

int32_t cAnimResourceConst::ImageChannelCount() const { return mHeader->channelCount; }

int32_t cAnimResourceConst::ImageEventKeyCount() const { return mHeader->eventKeyCount; }

const uint8_t *cAnimResourceConst::ImageChannelBytes(int32_t r) const
{
    return reinterpret_cast<const uint8_t *>(mRecords) + kRecordStride * r;
}

const image::ChannelRecord *cAnimResourceConst::ImageChannel(int32_t r) const
{
    return mRecords + r;
}

image::ElementV6 *cAnimResourceConst::ImageElement(int32_t r, int32_t e) const
{
    return reinterpret_cast<image::ElementV6 *>(static_cast<uint8_t *>(ImageChannel(r)->keyChannels) +
                                                kElementStride * e);
}

// A record's label: its index formatted and dropped, then its name.
void cAnimResourceConst::LabelRecord(Writer *writer, int32_t r) const
{
    nTSSG::SGLocalString label;
    label.value.Sprintf(kRecordLabel, r);
    writer->WriteRZCharStr(ImageChannel(r)->name);
}

// An element's label: its index formatted and dropped, then its name.
void cAnimResourceConst::LabelElement(Writer *writer, int32_t r, int32_t e) const
{
    nTSSG::SGLocalString label;
    label.value.Sprintf(kElementLabel, e);
    writer->WriteRZCharStr(ImageElement(r, e)->name);
}

// The header: its words and bytes, four markers, the nine floats from +0x1c, both names and the pad after them.
void cAnimResourceConst::WriteHeader(Writer *writer) const
{
    writer->SetUint16(Load<uint16_t>(ImageHeaderBytes() + 0));
    writer->SetUint16(Load<uint16_t>(ImageHeaderBytes() + 2));
    writer->SetUint16(Load<uint16_t>(ImageHeaderBytes() + 4));
    writer->SetByte(ImageHeaderBytes()[6]);
    writer->SetByte(ImageHeaderBytes()[7]);
    writer->SetUint32(Load<uint32_t>(ImageHeaderBytes() + 8));
    Mark(writer);
    Mark(writer);
    Mark(writer);
    Mark(writer);
    for (uint32_t offset = 0x1c; offset <= 0x3c; offset += 4)
        writer->SetFloat32(Load<float>(ImageHeaderBytes() + offset));
    cAnimResourceConst::WriteNamedBytes(writer, kSkeletonTag, mHeader->name,
                                                 ImageHeaderBytes()[0xb] + 1u);
    cAnimResourceConst::WriteNamedBytes(writer, kStringName, mHeader->name2,
                                                 ImageHeaderBytes()[6] + 1u);
    Pad(writer, (ImageHeaderBytes()[0xb] - 2 + ImageHeaderBytes()[6]) & 3);
}

void cAnimResourceConst::WriteRecords(Writer *writer, bool labelled) const
{
    for (int32_t r = 0; r < ImageChannelCount(); ++r) {
        if (labelled) LabelRecord(writer, r);
        Mark(writer);
        Mark(writer);
        writer->SetUint16(Load<uint16_t>(ImageChannelBytes(r) + 8));
        writer->SetUint16(Load<uint16_t>(ImageChannelBytes(r) + 0xa));
        writer->SetByte(ImageChannelBytes(r)[0xc]);
        writer->SetByte(ImageChannelBytes(r)[0xd]);
        writer->SetUint16(Load<uint16_t>(ImageChannelBytes(r) + 0xe));
        Mark(writer);
        Mark(writer);
        Mark(writer);
    }
    uint32_t sum = 0;
    for (int32_t r = 0; r < ImageChannelCount(); ++r) {
        cAnimResourceConst::WriteNamedBytes(writer, kRecordNames, ImageChannel(r)->name,
                                                     ImageChannel(r)->nameLength + 1u);
        sum += 1 + ImageChannel(r)->nameLength;
    }
    Pad(writer, Remainder4(sum));
}

void cAnimResourceConst::WriteElements(Writer *writer, bool labelled) const
{
    for (int32_t r = 0; r < ImageChannelCount(); ++r) {
        if (labelled) LabelRecord(writer, r);
        for (int32_t e = 0; e < ImageChannel(r)->keyChannelCount; ++e) {
            if (labelled) LabelElement(writer, r, e);
            const image::ElementV6 *const element = ImageElement(r, e);
            Mark(writer);
            Mark(writer);
            writer->SetUint32(element->unknown8);
            Mark(writer);
            writer->SetUint32(element->flags);
            if (labelled) {
                writer->SetUint16(element->flags & 0x7fff);
                writer->SetUint8((element->flags >> 15) & 1);
                writer->SetUint8(reinterpret_cast<const uint8_t *>(&element->flags)[2] & 1);
                writer->SetByte((element->flags >> 17) & 0x1f);
                writer->SetByte((element->flags >> 22) & 7);
                writer->SetByte((element->flags >> 25) & 0xf);
                writer->SetByte(element->flags >> kComponentCountShift);
            }
            Mark(writer);
        }
    }
    uint32_t sum = 0;
    for (int32_t r = 0; r < ImageChannelCount(); ++r) {
        if (labelled) LabelRecord(writer, r);
        for (int32_t e = 0; e < ImageChannel(r)->keyChannelCount; ++e) {
            if (labelled) LabelElement(writer, r, e);
            const char *const name = ImageElement(r, e)->name;
            const uint32_t length = static_cast<uint32_t>(std::strlen(name));
            cAnimResourceConst::WriteNamedBytes(writer, kElementNames, name, length + 1);
            sum += length + 1;
        }
    }
    Pad(writer, Remainder4(sum));
}

// Each component's descriptor word, its names (labelled) and its packed format byte.
void cAnimResourceConst::WriteComponents(Writer *writer, bool labelled) const
{
    for (int32_t r = 0; r < ImageChannelCount(); ++r) {
        if (labelled) LabelRecord(writer, r);
        for (int32_t e = 0; e < ImageChannel(r)->keyChannelCount; ++e) {
            if (labelled) LabelElement(writer, r, e);
            const image::ElementV6 *const element = ImageElement(r, e);
            if (!(element->flags & kComponentMask)) continue;
            for (uint32_t k = 0; k < element->flags >> kComponentCountShift; ++k) {
                if (labelled) LabelComponent(writer, k);
                writer->SetUint16(element->components[k].desc & 0xffff);
                if (labelled) {
                    nTSSG::SGLocalString format;
                    nTSSG::SGLocalString tangents;
                    if (const char *text = TangentText((element->components[k].desc >> 16) & 3))
                        tangents.value.FromChar(text);
                    if (const char *text = FormatText(element->components[k].desc)) format.value.FromChar(text);
                    writer->WriteRZCharStr(tangents.Text());
                    writer->WriteRZCharStr(format.Text());
                }
                const uint32_t desc = element->components[k].desc;
                const uint8_t packed = static_cast<uint8_t>(
                    ((((desc >> 21) & 1) << 3 | ((desc >> 18) & 7)) << 2) | ((desc >> 16) & 3));
                writer->SetByte(packed);
                writer->SetByte(0);
                Mark(writer);
            }
        }
    }
}

// Each component's keys in its format's layout (desc bits 16-17; 3 writes none), wider with a float when the key type
// is 32 FloatingPoint; labelled, each key's decoded floats after its fields.
void cAnimResourceConst::WriteKeys(Writer *writer, bool labelled) const
{
    Decoded decoded[3];
    for (int32_t r = 0; r < ImageChannelCount(); ++r) {
        if (labelled) LabelRecord(writer, r);
        for (int32_t e = 0; e < ImageChannel(r)->keyChannelCount; ++e) {
            if (labelled) LabelElement(writer, r, e);
            image::ElementV6 *const element = ImageElement(r, e);
            if (!(element->flags & kComponentMask)) continue;
            for (uint32_t k = 0; k < element->flags >> kComponentCountShift; ++k) {
                if (labelled) LabelComponent(writer, k);
                const image::Component *components = element->components;
                const uint32_t format = (components[k].desc >> 16) & 3;
                if (format == 3) continue;
                const uint8_t *const keys = static_cast<const uint8_t *>(components[k].keys);
                if ((components[k].desc & 0xffff) == 0) continue;
                uint32_t i = 0;
                do {
                    const bool wide = (components[k].desc & kWideMask) == kWideType;
                    switch (format) {
                    case 0:
                        if (wide) {
                            writer->SetFloat32(Load<float>(keys + 4 * i));
                        } else {
                            writer->SetSint16(Load<uint16_t>(keys + 2 * i));
                        }
                        break;
                    case 1:
                        if (wide) {
                            writer->SetUint16(Load<uint16_t>(keys + 8 * i));
                            writer->SetFloat32(Load<float>(keys + 8 * i + 2));
                            writer->SetSint16(Load<uint16_t>(keys + 8 * i + 6));
                        } else {
                            writer->SetUint32(Load<uint32_t>(keys + 6 * i));
                            writer->SetSint16(Load<uint16_t>(keys + 6 * i + 4));
                        }
                        break;
                    default:
                        if (wide) {
                            writer->SetUint16(Load<uint16_t>(keys + 10 * i));
                            writer->SetFloat32(Load<float>(keys + 10 * i + 2));
                            writer->SetSint16(Load<uint16_t>(keys + 10 * i + 6));
                            writer->SetSint16(Load<uint16_t>(keys + 10 * i + 8));
                        } else {
                            writer->SetUint32(Load<uint32_t>(keys + 8 * i));
                            writer->SetSint16(Load<uint16_t>(keys + 8 * i + 4));
                            writer->SetSint16(Load<uint16_t>(keys + 8 * i + 6));
                        }
                        break;
                    }
                    if (labelled) LabelKey(writer, element, k, i, &decoded[format]);
                    ++i;
                    components = element->components;
                } while (i < (components[k].desc & 0xffff));
            }
        }
    }
}

// The IK chains: each chain's words, its strategy's type id (the type record's name released after), its eight link
// words; then each chain's targets.
void cAnimResourceConst::WriteChains(Writer *writer, bool labelled) const
{
    for (int32_t r = 0; r < ImageChannelCount(); ++r) {
        if (labelled) LabelRecord(writer, r);
        for (int32_t c = 0; c < ImageChannel(r)->chainCount; ++c) {
            const uint8_t *const chain = ImageChannel(r)->chains + kChainStride * c;
            Mark(writer);
            Mark(writer);
            writer->SetUint16(Load<uint16_t>(chain + 8));
            writer->SetUint16(Load<uint16_t>(chain + 0xa));
            writer->SetUint32(Load<uint32_t>(chain + 0xc));
            writer->SetByte(0);
            writer->SetUint32(Load<uint32_t>(chain + 0x11));
            writer->SetByte(0);
            // the director's IK strategy for the chain; only its type id is written
            cIIKStrategy *const strategy = Load<cIIKStrategy *>(chain + kChainObjectOffset);
            const cPersistTypeInfo type = strategy->GetTypeInfo();
            try {
                writer->SetUint32(type.mTypeId);
            } catch (...) {
                ReleaseOnUnwind(type.mName);
                throw;
            }
            if (type.mName) ReleaseOrTerminate(type.mName);
            for (uint32_t offset = 0x1a; offset <= 0x3d; offset += 5) {
                writer->SetUint32(Load<uint32_t>(chain + offset));
                writer->SetByte(0);
            }
            Mark(writer);
        }
    }
    for (int32_t r = 0; r < ImageChannelCount(); ++r) {
        if (labelled) LabelRecord(writer, r);
        for (int32_t c = 0; c < ImageChannel(r)->chainCount; ++c) {
            const uint8_t *const chain = ImageChannel(r)->chains + kChainStride * c;
            for (int32_t t = 0; t < Load<uint16_t>(chain + kChainTargetCountOffset); ++t) {
                const uint8_t *const target = Load<const uint8_t *>(chain + kChainTargetsOffset) + kTargetStride * t;
                Mark(writer);
                Mark(writer);
                writer->SetUint16(Load<uint16_t>(target + 8));
                writer->SetUint16(Load<uint16_t>(target + 0xa));
                writer->SetByte(target[0xc]);
                for (uint32_t offset = 0xd; offset <= 0x26; offset += 5) {
                    writer->SetUint32(Load<uint32_t>(target + offset));
                    writer->SetByte(0);
                }
            }
        }
    }
}

// The event keys' words, then their texts. Returns the count last read.
int32_t cAnimResourceConst::WriteEvents(Writer *writer) const
{
    for (int32_t e = 0; e < ImageEventKeyCount(); ++e) {
        const uint8_t *const key = mEventKeys + kEventKeyStride * e;
        Mark(writer);
        writer->SetUint16(Load<uint16_t>(key + 4));
        writer->SetSint16(Load<uint16_t>(key + 6));
        writer->SetUint16(Load<uint16_t>(key + 8));
        Mark(writer);
    }
    int32_t count;
    for (int32_t e = 0; e < (count = ImageEventKeyCount()); ++e) {
        const uint8_t *const key = mEventKeys + kEventKeyStride * e;
        writer->SetBytes(Load<void *>(key + 0xa), Load<uint16_t>(key + 8) + 1u);
    }
    return count;
}

// 0xa17880 (thiscall on the writer, ret 0xc): the bytes through the writer's slot 22; the name is not written. Not
// hooked (16 bytes): in effect through its only caller, Write.
uint32_t cAnimResourceConst::WriteNamedBytes(ifaces::cIGZPersistWriter *writer, const char *name,
                                                      const void *data, uint32_t size)
{
    static_cast<void>(name);
    return writer->SetBytes(const_cast<void *>(data), size);
}

// 0xa178a0 (ret 4): the writer is asked for kLabelIid (the answer held, released at the end and on unwind); the
// header's version byte set to 7; the type record written (its name released after, and on unwind); cSGResource's
// part; the image size (face slot 64); then the header, the records and their names, the elements and their names,
// the components, the keys, the IK chains and their targets, and the event keys and texts. Returns the held answer's
// release result, else the last event count read.
uint32_t cAnimResourceConst::WriteImage(ifaces::cIGZPersistWriter *writer)
{
    RZAutoRef answer{nullptr};
    int32_t count;
    try {
        void **const out = reinterpret_cast<void **>(answer.Reset());
        const bool labelled = reinterpret_cast<cIGZUnknown *>(writer)->QueryInterface(kLabelIid, out);
        mHeader->version = kImageVersion;
        cPersistTypeInfo info = cAnimResourceConst::GetTypeInfo();
        cPersistTypeInfo *const record = &info;
        try {
            writer->WriteTypeInfo(record);
        } catch (...) {
            ReleaseOnUnwind(info.mName);
            throw;
        }
        if (info.mName) ReleaseOrTerminate(info.mName);
        cSGResource::WriteResource(writer);
        // receiver: cIAnimResourceConst (slot 64, ImageSize), through the face's vtable
        writer->SetUint32(static_cast<cIAnimResourceConst *>(this)->ImageSize());
        WriteHeader(writer);
        WriteRecords(writer, labelled);
        WriteElements(writer, labelled);
        WriteComponents(writer, labelled);
        WriteKeys(writer, labelled);
        WriteChains(writer, labelled);
        count = WriteEvents(writer);
    } catch (...) {
        ReleaseOnUnwind(answer.mObject);
        throw;
    }
    if (answer.mObject) return ReleaseOrTerminate(static_cast<cIGZUnknown *>(answer.mObject));
    return static_cast<uint32_t>(count);
}

// The virtual base's slot 5 (declared void as cSGResource's): WriteImage's work, its answer dropped (the hook's adapter
// passes it on).
void cAnimResourceConst::Write(ifaces::cIGZPersistWriter *writer) { WriteImage(writer); }

} // namespace nGZSceneDBAnim
