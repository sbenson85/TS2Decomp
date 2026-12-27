#include "sg/cSharedChannelCubicKeysConstProxy4.h"

#include "game/game.h"
#include "game/vtable.h"
#include "rz/cRZString.h"
#include "sg/SGUtilities.h"
#include "sg/ChannelTypeTable.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cChannelType.h"
#include "sg/cIKChain.h"
#include "ifaces/cIAnimTarget.h"
#include "ifaces/cIChannelHandler.h"
#include "ifaces/cIChannelType.h"
#include "sg/cSharedChannelCubicKeysProxyFamily.h"

#include <cstring>
#include <emmintrin.h>
#include <new>
#include <string>

// The constructor's hook symbol (the header's AN_cSharedChannelCubicKeysConstProxy4_Constructor).
#pragma comment(linker, "/alternatename:_AN_cSharedChannelCubicKeysConstProxy4_Constructor=??0cSharedChannelCubicKeysConstProxy4@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {
namespace {

// The family's bodies take the element as image::ElementV3 but reach every slot through the element's own vtable
// (QueryInterface, Slot17 and Hermite read no field), so they act on this object as on the image's.
cSharedChannelCubicKeysProxyFamily *Family(cSharedChannelCubicKeysConstProxy4 *proxy)
{
    return reinterpret_cast<cSharedChannelCubicKeysProxyFamily *>(proxy);
}

// The original does its rounding arithmetic in SSE (MXCSR rounding), never on the x87 stack; MSVC sometimes picks x87
// for a final multiply or an int-to-float conversion, which would round by the caller's x87 control word. These pin
// the inexact operations to SSE.
float SseMul(float a, float b)
{
    return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a), _mm_set_ss(b)));
}

float SseSub(float a, float b)
{
    return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a), _mm_set_ss(b)));
}

float SseFromInt(int32_t v)
{
    return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(), v));
}

// The image's scale constants (all powers of two).
constexpr float kScaleType0 = 0.0078125f;                  // 2^-7, 0xe2e994: int16 keys of type 0
constexpr float kScaleType4 = 0.0009765625f;               // 2^-10, 0xd9f444: int16 keys of type 4, packed mantissa
constexpr float kScaleTypeC = 0.000244140625f;             // 2^-12, 0xe2ae20: int16 keys of type 0xc
constexpr float kPackedExponentScale = 4.76837158203125e-7f; // 2^-21, 0xe667ac

uint16_t Word(const uint8_t *at)
{
    uint16_t v;
    std::memcpy(&v, at, sizeof(v));
    return v;
}

int16_t Short(const uint8_t *at)
{
    int16_t v;
    std::memcpy(&v, at, sizeof(v));
    return v;
}

uint32_t Dword(const uint8_t *at)
{
    uint32_t v;
    std::memcpy(&v, at, sizeof(v));
    return v;
}

float Float(const uint8_t *at)
{
    float v;
    std::memcpy(&v, at, sizeof(v));
    return v;
}

// Keys of 2-byte signed values: both decoded with the type's scale, then subtracted.
float Int16Delta(const uint8_t *keys, uint32_t index, float scale)
{
    const float current = static_cast<float>(Short(keys + 2 * index)) * scale;
    const float previous = static_cast<float>(Short(keys + 2 * index - 2)) * scale;
    return current - previous;
}

// The packed keys: the raw difference, times the current key's scale word: 2^(bits 10-14) * 2^-21 * (bits 0-9) *
// 2^-10, negated when bit 15 is set.
float PackedDelta(float current, float previous, uint16_t scaleWord)
{
    const float delta = current - previous;
    float scale = static_cast<float>(1u << ((scaleWord >> 10) & 0x1f));
    scale *= kPackedExponentScale;
    scale *= static_cast<float>(scaleWord & 0x3ff);
    scale *= kScaleType4;
    if (scaleWord & 0x8000) scale = -scale;
    return SseMul(scale, delta);
}

// AN-1d constants.
constexpr float kScalePacked5 = 0.00048828125f;    // 2^-11, 0xe667b4: packed values of types 5 and 6
constexpr float kScalePackedD = 0.0001220703125f;  // 2^-13, 0xe667b0: packed values of types 0xd and 0xe
constexpr float kTicksPerKey = 33.33333206176758f; // 0xe62cac: keys without stored times are this many ticks apart
constexpr float kTickBias = 0.1666666716337204f;   // 0xdb6878, added before truncating

float Bits(uint32_t bits)
{
    float v;
    std::memcpy(&v, &bits, sizeof(v));
    return v;
}

// The time of keys that store none (types 0, 4, 0xc, 0x10): index * ticks + bias, truncated toward zero (the original
// sets the x87 rounding to chop around its conversion and restores it).
float ComputedTime(uint32_t index)
{
    const __m128d wide = _mm_set_sd(static_cast<double>(index)); // exact
    const __m128 ticks = _mm_add_ss(_mm_mul_ss(_mm_cvtsd_ss(_mm_setzero_ps(), wide), _mm_set_ss(kTicksPerKey)),
                                    _mm_set_ss(kTickBias));
    return SseFromInt(_mm_cvttss_si32(ticks));
}

// The 15-bit time of the packed keys whose first dword holds a time and a 17-bit signed value.
float PackedTime(const uint8_t *key)
{
    return static_cast<float>(Dword(key) & 0x7fff);
}

float PackedValue(const uint8_t *key, float scale)
{
    return static_cast<float>(static_cast<int32_t>(Dword(key)) >> 15) * scale;
}

bool HasKeys(uint32_t type)
{
    switch (type) {
    case 0x0: case 0x1: case 0x2: case 0x4: case 0x5: case 0x6: case 0xc: case 0xd: case 0xe: case 0x10: case 0x11:
    case 0x12:
        return true;
    default:
        return false;
    }
}

// Key `index`'s time; 0 for the types without keys (slots 46, 50, 51 and the decoder).
float KeyTimeOf(uint32_t type, const uint8_t *keys, uint32_t index)
{
    switch (type) {
    case 0x0: case 0x4: case 0xc: case 0x10:
        return ComputedTime(index);
    case 0x1: case 0x5: case 0xd:
        return PackedTime(keys + 6 * index);
    case 0x2: case 0x6: case 0xe:
        return PackedTime(keys + 8 * index);
    case 0x11:
        return static_cast<float>(Word(keys + 8 * index));
    case 0x12:
        return static_cast<float>(Word(keys + 10 * index));
    default:
        return 0.0f;
    }
}

// Key `index`'s value as float bits: the float keys are copied unchanged (signalling NaNs too). Only for HasKeys types.
uint32_t KeyValueBits(uint32_t type, const uint8_t *keys, uint32_t index)
{
    float value;
    switch (type) {
    case 0x0: value = static_cast<float>(Short(keys + 2 * index)) * kScaleType0; break;
    case 0x4: value = static_cast<float>(Short(keys + 2 * index)) * kScaleType4; break;
    case 0xc: value = static_cast<float>(Short(keys + 2 * index)) * kScaleTypeC; break;
    case 0x10: return Dword(keys + 4 * index);
    case 0x1: value = PackedValue(keys + 6 * index, kScaleType0); break;
    case 0x5: value = PackedValue(keys + 6 * index, kScalePacked5); break;
    case 0xd: value = PackedValue(keys + 6 * index, kScalePackedD); break;
    case 0x2: value = PackedValue(keys + 8 * index, kScaleType0); break;
    case 0x6: value = PackedValue(keys + 8 * index, kScalePacked5); break;
    case 0xe: value = PackedValue(keys + 8 * index, kScalePackedD); break;
    case 0x11: return Dword(keys + 8 * index + 2);
    default: return Dword(keys + 10 * index + 2); // 0x12
    }
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

// Key index+1 minus key index, decoded by type, the packed ones times key index's tangent-out scale word. 0 at the
// last key (index == count - 1, so never for count 0) and for single-key components.
float KeyDeltaOut(uint32_t type, const image::Component &component, uint32_t index)
{
    const uint8_t *const keys = static_cast<const uint8_t *>(component.keys);
    const uint32_t count = component.desc & 0xffff;
    const bool none = index == count - 1 || count == 1;
    switch (type) {
    case 0x0:
        return none ? 0.0f : Int16Delta(keys, index + 1, kScaleType0);
    case 0x4:
        return none ? 0.0f : Int16Delta(keys, index + 1, kScaleType4);
    case 0xc:
        return none ? 0.0f : Int16Delta(keys, index + 1, kScaleTypeC);
    case 0x10:
        return none ? 0.0f : SseSub(Float(keys + 4 * index + 4), Float(keys + 4 * index));
    case 0x1: case 0x5: case 0xd: { // scale word at +4 (shared with tangent in)
        if (none) return 0.0f;
        const uint8_t *const key = keys + 6 * index;
        return PackedDelta(PackedTime(key + 6), PackedTime(key), Word(key + 4));
    }
    case 0x2: case 0x6: case 0xe: { // tangent-out scale word at +6
        if (none) return 0.0f;
        const uint8_t *const key = keys + 8 * index;
        return PackedDelta(PackedTime(key + 8), PackedTime(key), Word(key + 6));
    }
    case 0x11: {
        if (none) return 0.0f;
        const uint8_t *const key = keys + 8 * index;
        return PackedDelta(static_cast<float>(Word(key + 8)), static_cast<float>(Word(key)), Word(key + 6));
    }
    case 0x12: {
        if (none) return 0.0f;
        const uint8_t *const key = keys + 10 * index;
        return PackedDelta(static_cast<float>(Word(key + 10)), static_cast<float>(Word(key)), Word(key + 8));
    }
    default:
        // ORIGINAL-BUG: as in Proxy4KeyDelta, the types without keys return the index argument's bits.
        return Bits(index);
    }
}

} // namespace

float Proxy4KeyTime(uint32_t type, const uint8_t *keys, uint32_t index)
{
    return KeyTimeOf(type, keys, index);
}

uint32_t Proxy4KeyValueBits(uint32_t type, const uint8_t *keys, uint32_t index)
{
    return KeyValueBits(type, keys, index);
}

// 0xa2dd20. Index 0 and single-key components give 0. Types without a case return the bits of `index` as a float: the
// original has no return value there and leaves its stack argument in st0.
float Proxy4KeyDelta(uint32_t type, const image::Component &component, uint32_t index)
{
    const uint8_t *const keys = static_cast<const uint8_t *>(component.keys);
    const bool none = index == 0 || static_cast<uint16_t>(component.desc) == 1;
    switch (type) {
    case 0x0:
        return none ? 0.0f : Int16Delta(keys, index, kScaleType0);
    case 0x4:
        return none ? 0.0f : Int16Delta(keys, index, kScaleType4);
    case 0xc:
        return none ? 0.0f : Int16Delta(keys, index, kScaleTypeC);
    case 0x10:
        return none ? 0.0f : SseSub(Float(keys + 4 * index), Float(keys + 4 * index - 4));
    case 0x1: case 0x5: case 0xd: { // 6-byte keys: a 15-bit value, a word, the scale word
        if (none) return 0.0f;
        const uint8_t *const key = keys + 6 * index;
        return PackedDelta(static_cast<float>(Dword(key) & 0x7fff), static_cast<float>(Dword(key - 6) & 0x7fff),
                           Word(key + 4));
    }
    case 0x2: case 0x6: case 0xe: { // 8-byte keys: a 15-bit value, a word, the scale word, a word
        if (none) return 0.0f;
        const uint8_t *const key = keys + 8 * index;
        return PackedDelta(static_cast<float>(Dword(key) & 0x7fff), static_cast<float>(Dword(key - 8) & 0x7fff),
                           Word(key + 4));
    }
    case 0x11: { // 8-byte keys: a 16-bit value, two words, the scale word
        if (none) return 0.0f;
        const uint8_t *const key = keys + 8 * index;
        return PackedDelta(static_cast<float>(Word(key)), static_cast<float>(Word(key - 8)), Word(key + 6));
    }
    case 0x12: { // 10-byte keys: a 16-bit value, two words, the scale word, a word
        if (none) return 0.0f;
        const uint8_t *const key = keys + 10 * index;
        return PackedDelta(static_cast<float>(Word(key)), static_cast<float>(Word(key - 10)), Word(key + 6));
    }
    default: {
        // ORIGINAL-BUG: no value for the types without keys of their own (3, 7-0xb, 0xf, 0x13-0x1f); st0 gets the
        // index argument's bits.
        float bits;
        std::memcpy(&bits, &index, sizeof(bits));
        return bits;
    }
    }
}

// Out of line, so the hook row has a body to name.
cSharedChannelCubicKeysConstProxy4::cSharedChannelCubicKeysConstProxy4() {}

// 0xa2db10: ReadImage (0xa16630) and BuildFromSource call it on each v6 element: the constructor in place, which stores
// the vtable and nothing else.
cSharedChannelCubicKeysConstProxy4 *cSharedChannelCubicKeysConstProxy4::PlaceVTable()
{
    return new (this) cSharedChannelCubicKeysConstProxy4;
}

// ---- cIGZUnknown and the referent ----

bool cSharedChannelCubicKeysConstProxy4::QueryInterface(uint32_t riid, void **ppv) { return Family(this)->QueryInterface(riid, ppv); }
// The element lives as long as its image: no count.
uint32_t cSharedChannelCubicKeysConstProxy4::AddRef() { return 1; }
uint32_t cSharedChannelCubicKeysConstProxy4::Release() { return 1; }
void cSharedChannelCubicKeysConstProxy4::Read(ifaces::cIGZPersistReader *) {}

// 0xa32600. As v3's GetTypeName (0xa2a0c0): the name has 34 characters, so the std::string allocates a 0x30-byte
// buffer (capacity 0x2f), then the string is AddRef'd (its slot 1). The original frees the string block if building
// the text throws.
cPersistTypeInfo cSharedChannelCubicKeysConstProxy4::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = new ::cRZString("cSharedChannelCubicKeysConstProxy4");
    info.mName->AddRef();
    info.mTypeId = kTypeId;
    info.mVersion = 2;
    return info;
}

void cSharedChannelCubicKeysConstProxy4::Write(ifaces::cIGZPersistWriter *) {}

// shared_vf_a29850 (folded with six other image-element classes): the owner's virtual base (the cISGResource face of
// the cAnimResourceConst), 0 without an owner. The referent slot is declared a word (other classes answer a number
// there), so the face is handed out as one.
void *cSharedChannelCubicKeysConstProxy4::GetOwnerInfo()
{
    if (owner == nullptr) return 0;
    return static_cast<nGZSceneGraph::cISGResource *>(owner);
}

// ---- cISharedChannel: an element is read-only, so the setters do nothing ----

uint32_t cSharedChannelCubicKeysConstProxy4::SetTarget(void *, uint32_t) { return 0; }
void cSharedChannelCubicKeysConstProxy4::SetOwner(void *) {}
uint32_t cSharedChannelCubicKeysConstProxy4::SetName(const char *) { return 0; }
std::string *cSharedChannelCubicKeysConstProxy4::SetText(const char *) { return nullptr; }
void cSharedChannelCubicKeysConstProxy4::Unidentified11(uint32_t) {}
bool cSharedChannelCubicKeysConstProxy4::IsConstant() { return false; }
void cSharedChannelCubicKeysConstProxy4::Collapse() {}
uint32_t cSharedChannelCubicKeysConstProxy4::ForEachBetween(float, float, float, uint32_t) { return 0; }

// 0xa2db60: the channel type object at flags bits 22-24 of the image's table of the six cChannelType singletons'
// virtual bases (ChannelTypeAt fills the table on first use).
ifaces::cIChannelType *cSharedChannelCubicKeysConstProxy4::GetTarget()
{
    return ChannelTypeView(ChannelTypeAt(static_cast<uint8_t>((flags >> 22) & 7)));
}

// 0xa2db20: the word at flags bits 17-21 of the image's 31-word channel table (0x1069a90, read by 0xa2e050).
uint32_t cSharedChannelCubicKeysConstProxy4::ChannelTypeId()
{
    return ChannelWordAt(static_cast<uint8_t>((flags >> 17) & 0x1f));
}

uint32_t cSharedChannelCubicKeysConstProxy4::ApplyCached(float time, uint32_t a, uint32_t b, uint32_t c)
{
    return Family(this)->ApplyCached(time, a, b, c);
}

// shared_vf_a29980: asks slot 4 of the slot 15 object for a handler and returns what its slot 6 makes of the arguments
// and this element.
uint32_t cSharedChannelCubicKeysConstProxy4::Apply(float time, int32_t *ids, void *other)
{
    return GetTarget()->GetHandler()->Apply(time, ids, other, this);
}

const char *cSharedChannelCubicKeysConstProxy4::GetName() { return name; }

// 0xa32520: the name, side-swapped, appended to the builder. The original leaves in eax what the builder's last slot
// answered (AppendSideSwappedName returns nothing here); no caller reads it.
uint32_t cSharedChannelCubicKeysConstProxy4::CopySwappedNameTo(void *string)
{
    nGZSceneGraph::AppendSideSwappedName(name, static_cast<cIGZUnknown *>(string));
    return 0;
}

uint32_t cSharedChannelCubicKeysConstProxy4::GetNameCrc() { return nameCrc; }

// 0xa32460. The local string is destroyed on the way out, also when slot 20 throws.
uint32_t cSharedChannelCubicKeysConstProxy4::GetSwappedNameCrc()
{
    // In a union, so only Construct() / Destruct() build and destroy it (not also the class's own members' code).
    struct Local {
        union {
            ::cRZString string;
        };
        Local() { string.Construct(); }
        ~Local() { string.Destruct(); }
        Local(const Local &) = delete;
        Local &operator=(const Local &) = delete;
    } local;
    // Slot 20 (0xa32520 for this class), a virtual call: the side-swapped name appended to the string.
    CopySwappedNameTo(&local.string);
    return nGZSceneGraph::NameCrc(local.string.ToChar());
}

namespace {

// Slots 23 and 25's walk: item number `flags` bits 25-28 (re-read at each item) over every item of every group of the
// owner's targets, numbered from 0 in group order. Null when the bits are 0xf or there are fewer items.
cIIKChain *FindTargetItem(cSharedChannelCubicKeysConstProxy4 *element)
{
    if ((element->flags & 0x1e000000u) == 0x1e000000u) return nullptr;
    // The owner's cIAnimResourceConst face (+0x2c), re-read from the element at each use (no null test: the original
    // adds the offset unconditionally).
    auto targets = [element]() -> cIAnimResourceConst & { return *element->owner; };
    // slot 51 counts its groups (0xa16530)
    const uint32_t groups = targets().TargetCount();
    int32_t number = -1;
    for (uint32_t g = 0; g < groups; ++g) {
        // slot 21 is group g (0xa10da0)
        ifaces::cIAnimTarget *const group = targets().GetTargetConst(g);
        // a cAnimTargetConstProxy (vtable 0xe68444): it counts its items and gives item i.
        const uint32_t items = group->ChainsCount();
        for (uint32_t i = 0; i < items; ++i) {
            cIIKChain *const item = static_cast<cIIKChain *>(group->ChainsAt(i));
            ++number;
            if (number == static_cast<int32_t>((element->flags >> 25) & 0xf)) return item;
        }
    }
    return nullptr;
}

} // namespace

// 0xa31300
cIIKChain *cSharedChannelCubicKeysConstProxy4::FindTextItem()
{
    return FindTargetItem(this);
}

// 0xa313d0
const char *cSharedChannelCubicKeysConstProxy4::GetText()
{
    void *const item = FindTargetItem(this);
    if (item == nullptr) return nullptr;
    return static_cast<cIIKChain *>(item)->GetName();
}

// 0xa313b0
int32_t cSharedChannelCubicKeysConstProxy4::FindTextIndex()
{
    const uint32_t value = (flags >> 25) & 0xf;
    return value == 0xf ? -1 : static_cast<int32_t>(value);
}

// 0xa2dbd0
float cSharedChannelCubicKeysConstProxy4::Duration()
{
    return static_cast<float>(flags & 0x7fff);
}

uint32_t cSharedChannelCubicKeysConstProxy4::ReplacesBase() { return (flags >> 15) & 1; }
bool cSharedChannelCubicKeysConstProxy4::GetFlag() { return ((flags >> 16) & 1) != 0; }

// ---- cISharedChannelCubicKeys: the editing slots do nothing ----

void cSharedChannelCubicKeysConstProxy4::ReserveKeys(uint32_t, uint32_t) {}
void cSharedChannelCubicKeysConstProxy4::AddKey(float, float, float, float, uint32_t, bool) {}
void cSharedChannelCubicKeysConstProxy4::InsertKey(float, float, float, float, uint32_t, bool) {}
void cSharedChannelCubicKeysConstProxy4::EraseKey(uint32_t, uint32_t) {}
void cSharedChannelCubicKeysConstProxy4::ClearKeys(uint32_t) {}
void cSharedChannelCubicKeysConstProxy4::ClearAllKeys() {}
void cSharedChannelCubicKeysConstProxy4::SetKeyTime(float, uint32_t, uint32_t) {}
void cSharedChannelCubicKeysConstProxy4::SetKeyValue(float, uint32_t, uint32_t) {}
void cSharedChannelCubicKeysConstProxy4::SetKeyInTangent(float, uint32_t, uint32_t) {}
void cSharedChannelCubicKeysConstProxy4::SetKeyOutTangent(float, uint32_t, uint32_t) {}
void cSharedChannelCubicKeysConstProxy4::SetReplacesBase(bool) {}
void cSharedChannelCubicKeysConstProxy4::MarkSteps() {}
void cSharedChannelCubicKeysConstProxy4::Optimize(bool, bool, cISharedChannelCubicKeys *) {}
void cSharedChannelCubicKeysConstProxy4::ShiftKeyTimes(uint32_t) {}
void cSharedChannelCubicKeysConstProxy4::FitTangents(uint32_t, uint32_t) {}
int32_t cSharedChannelCubicKeysConstProxy4::KeyCapacity(uint32_t) { return 0; }

// 0xa31ed0: the component's key type (descriptor bits 16-20) picks the decoder.
float cSharedChannelCubicKeysConstProxy4::KeyInTangent(uint32_t index, uint32_t component)
{
    const image::Component &c = components[component];
    return Proxy4KeyDelta((c.desc >> 16) & 0x1f, c, index);
}

// 0xa32540: 0 when slot 15 (a virtual call) returns null, else the count (descriptor bits 0-15).
int32_t cSharedChannelCubicKeysConstProxy4::KeyCount(uint32_t component)
{
    if (GetTarget() == nullptr) return 0;
    return static_cast<int32_t>(components[component].desc & 0xffff);
}

// 0xa31cc0
uint8_t cSharedChannelCubicKeysConstProxy4::HasSteps()
{
    return static_cast<uint8_t>((components[0].desc >> 21) & 1);
}

// 0xa11620. Each output is stored before the next is decoded.
__declspec(noinline) float __fastcall Proxy4DecodeKey(uint8_t type, const image::Component *component, uint32_t index,
                                                      float *value, float *tangentIn, float *tangentOut)
{
    // ORIGINAL-BUG: the types without keys store nothing and return the index argument's bits.
    if (!HasKeys(type)) return Bits(index);
    const uint32_t bits = KeyValueBits(type, static_cast<const uint8_t *>(component->keys), index);
    std::memcpy(value, &bits, sizeof(bits));
    *tangentIn = Proxy4KeyDelta(type, *component, index);
    *tangentOut = KeyDeltaOut(type, *component, index);
    return KeyTimeOf(type, static_cast<const uint8_t *>(component->keys), index);
}

// 0xa32420
float cSharedChannelCubicKeysConstProxy4::GetKey(uint32_t index, uint32_t component, float *value, float *tangentIn,
                                                 float *tangentOut)
{
    const image::Component &c = components[component];
    return Proxy4DecodeKey(static_cast<uint8_t>((c.desc >> 16) & 0x1f), &c, index, value, tangentIn, tangentOut);
}

// 0xa32280
float cSharedChannelCubicKeysConstProxy4::KeyTime(uint32_t index, uint32_t component)
{
    const image::Component &c = components[component];
    return KeyTimeOf((c.desc >> 16) & 0x1f, static_cast<const uint8_t *>(c.keys), index);
}

// 0xa31cd0
float cSharedChannelCubicKeysConstProxy4::KeyValue(uint32_t index, uint32_t component)
{
    const image::Component &c = components[component];
    const uint32_t type = (c.desc >> 16) & 0x1f;
    // ORIGINAL-BUG: the types without keys return the index argument's bits.
    if (!HasKeys(type)) return Bits(index);
    return Bits(KeyValueBits(type, static_cast<const uint8_t *>(c.keys), index));
}

// 0xa31f00
float cSharedChannelCubicKeysConstProxy4::KeyOutTangent(uint32_t index, uint32_t component)
{
    const image::Component &c = components[component];
    return KeyDeltaOut((c.desc >> 16) & 0x1f, c, index);
}

// 0xa31480. A NaN time searches backward and finds nothing.
int32_t cSharedChannelCubicKeysConstProxy4::FindKey(float time, uint32_t start, uint32_t component)
{
    const image::Component &c = components[component];
    const uint32_t count = c.desc & 0xffff;
    if (count == 0) return -1;
    const uint32_t type = (c.desc >> 16) & 0x1f;
    const uint8_t *const keys = static_cast<const uint8_t *>(c.keys);
    if (start >= count) start = count - 1;
    if (!(time >= KeyTimeOf(type, keys, start))) {
        for (uint32_t i = start; i != 0;) {
            --i;
            if (time >= KeyTimeOf(type, keys, i)) return static_cast<int32_t>(i);
        }
        return -1;
    }
    uint32_t i = start + 1;
    while (i < count && !(KeyTimeOf(type, keys, i) > time)) ++i;
    return static_cast<int32_t>(i - 1);
}

// 0xa31800. *first is written before *last; the backward search writes -1 to *first before looking.
bool cSharedChannelCubicKeysConstProxy4::FindKeyRange(float time1, float time2, uint32_t start, uint32_t component,
                                                      int32_t *first, int32_t *last)
{
    const image::Component &c = components[component];
    const uint32_t count = c.desc & 0xffff;
    if (count == 0) {
        *first = -1;
        *last = -1;
        return false;
    }
    const uint32_t type = (c.desc >> 16) & 0x1f;
    const uint8_t *const keys = static_cast<const uint8_t *>(c.keys);
    if (start >= count) start = count - 1;
    uint32_t next = 0;
    if (!(time1 >= KeyTimeOf(type, keys, start))) {
        *first = -1;
        for (uint32_t i = start; i != 0;) {
            --i;
            if (time1 >= KeyTimeOf(type, keys, i)) {
                *first = static_cast<int32_t>(i);
                next = i;
                break;
            }
        }
    } else {
        next = start + 1;
        while (next < count && !(KeyTimeOf(type, keys, next) > time1)) ++next;
        *first = static_cast<int32_t>(next - 1);
    }
    while (next < count && !(KeyTimeOf(type, keys, next) > time2)) ++next;
    *last = static_cast<int32_t>(next - 1);
    return true;
}

bool cSharedChannelCubicKeysConstProxy4::Hermite(float time, int32_t *index, uint32_t channel, float *value, float *slope)
{
    return Family(this)->Hermite(time, index, channel, value, slope);
}

void cSharedChannelCubicKeysConstProxy4::UnidentifiedSlot57(uint32_t, uint32_t) {}

// ---- adapters ----

using Adapters = cSharedChannelCubicKeysConstProxy4Adapters;

SharedChannelTypeName *__fastcall Adapters::GetTypeName(Object *self, void *, SharedChannelTypeName *out)
{
    cPersistTypeInfo info;
    [[msvc::forceinline_calls]] info = self->Object::GetTypeInfo();
    out->name = info.mName;
    out->typeId = info.mTypeId;
    out->count = info.mVersion;
    return out;
}
uint32_t __fastcall Adapters::GetSwappedNameCrc(Object *self, void *)
{
    [[msvc::forceinline_calls]] return self->Object::GetSwappedNameCrc();
}
const char *__fastcall Adapters::GetText(Object *self, void *)
{
    [[msvc::forceinline_calls]] return self->Object::GetText();
}
int32_t __fastcall Adapters::FindTextIndex(Object *self, void *)
{
    [[msvc::forceinline_calls]] return self->Object::FindTextIndex();
}
void *__fastcall Adapters::FindTextItem(Object *self, void *)
{
    [[msvc::forceinline_calls]] return self->Object::FindTextItem();
}
float __fastcall Adapters::Duration(Object *self, void *)
{
    [[msvc::forceinline_calls]] return self->Object::Duration();
}
float __fastcall Adapters::GetKey(Object *self, void *, uint32_t index, uint32_t channel, float *value,
                                  float *inTangent, float *outTangent)
{
    [[msvc::forceinline_calls]] return self->Object::GetKey(index, channel, value, inTangent, outTangent);
}
float __fastcall Adapters::KeyTime(Object *self, void *, uint32_t index, uint32_t channel)
{
    [[msvc::forceinline_calls]] return self->Object::KeyTime(index, channel);
}
float __fastcall Adapters::KeyValue(Object *self, void *, uint32_t index, uint32_t channel)
{
    [[msvc::forceinline_calls]] return self->Object::KeyValue(index, channel);
}
float __fastcall Adapters::KeyInTangent(Object *self, void *, uint32_t index, uint32_t channel)
{
    [[msvc::forceinline_calls]] return self->Object::KeyInTangent(index, channel);
}
float __fastcall Adapters::KeyOutTangent(Object *self, void *, uint32_t index, uint32_t channel)
{
    [[msvc::forceinline_calls]] return self->Object::KeyOutTangent(index, channel);
}
int32_t __fastcall Adapters::FindKey(Object *self, void *, float time, uint32_t start, uint32_t channel)
{
    [[msvc::forceinline_calls]] return self->Object::FindKey(time, start, channel);
}
bool __fastcall Adapters::FindKeyRange(Object *self, void *, float t1, float t2, uint32_t start, uint32_t channel,
                                       int32_t *first, int32_t *last)
{
    [[msvc::forceinline_calls]] return self->Object::FindKeyRange(t1, t2, start, channel, first, last);
}
int32_t __fastcall Adapters::KeyCount(Object *self, void *, uint32_t channel)
{
    [[msvc::forceinline_calls]] return self->Object::KeyCount(channel);
}
uint8_t __fastcall Adapters::HasSteps(Object *self, void *)
{
    [[msvc::forceinline_calls]] return self->Object::HasSteps();
}
float *__fastcall Adapters::EvaluateRange(Object *self, void *, float t1, float t2, float hold, uint32_t *start,
                                          uint32_t channel, float *v1, float *v2)
{
    [[msvc::forceinline_calls]] return self->Object::EvaluateRange(t1, t2, hold, start, channel, v1, v2);
}
bool __fastcall Adapters::Evaluate(Object *self, void *, float time, int32_t *index, uint32_t channel, float *out)
{
    [[msvc::forceinline_calls]] return self->Object::Evaluate(time, index, channel, out);
}

} // namespace nGZSceneDBAnim
