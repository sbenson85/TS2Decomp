// Differential tests for cTSConfigurationManager (src/ts/cTSConfigurationManager.h, lane IO): the constructor, destructor and
// factory, the slots that keep the settings (3, 4, 6, 8, 9, 12-18, QueryInterface on both faces) and the device record's
// helpers (0xccefa0, 0xccf4f0, 0xcd47d0, 0xcd5490, 0xcd4f00, 0xccf930, 0xcce860).
//
// A world is one manager in a guarded buffer (the original's constructor 0xccdf90 builds it on the original side and the
// adapter route, ours on the vtable route) with device records the test builds (tsconfig::Device: options with values and
// typed settings, two real property sets each), a real settings set (cGZPropertySetString) at +0x170, recording fakes for the
// framework (the settings service for Init) and the listener, and the option prefix and the activeDeviceNum name globals set
// to test text. A random sequence of slot calls runs on each side; after each call the result, the out-values, the manager's
// state and every set's contents (key text, value vtable, payload, the key text table, the cursor, the count) are appended to
// a blob, with the fakes' event logs and reference counts. Records Shutdown deletes are checked freed (FreeRecorder).
//
// Routes (tests/shape.h): 0 the original by RVA, 1 our object called through our vtable's slot where the game's holds the
// RVA, 2 the game-built object with an arity-matched trap in that slot of the game's vtable copy, called through the RVA
// hook's adapter where one is kept (SetCurrentDevice 0x7c4ff0) and through our vtable's member where the adapter was dropped
// (every other slot: callers.py found no reference outside our code, so they are in effect through the factory hook).
// Slot 6 (which slots 8 and 9 call through `this`) is a logging forwarder on every route's copy, so a devirtualised self-call
// shows as a missing event.
#include "code_patch.h"
#include "difftest.h"
#include "inline_any.h"
#include "vt_pairs.h"
#include "free_recorder.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "hook/hooks.h"
#include "game/vtable.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertySet.h"
#include "ts/cTSConfigurationManager.h"

#include <cctype>
#include <cstring>
#include <random>
#include <string>
#include <type_traits>
#include <vector>

namespace {
// The fakes' value words read by CaptureFakes: (fake index, a kind per value word: 'd' data, 'p' pointer).
constexpr svcfx::ValueKinds kValueKinds[] = {{0, "d"}};

using Mgr = cTSConfigurationManager;
using Adapters = cTSConfigurationManagerAdapters;
using tsconfig::Device;
using tsconfig::Option;
using tsconfig::Setting;
using tsconfig::Value;
using svcfx::Blob;
using svcfx::F;

constexpr uint32_t kPrefixCell = 0x10899f0;  // std::string (0x18 bytes)
constexpr uint32_t kFrameworkCell = 0x10c9378; // the service object (src/rz/Singleton_20ddfb.h RZFramework)
constexpr uint32_t kDeviceNumCell = 0x10899e0; // const char * (then +4 the list name, +8 the software flag name)
const char *OptionPrefixText() { return GameAddress<const std::string>(kPrefixCell)->c_str(); }
constexpr unsigned kFaces = 2;
constexpr uint32_t kFaceOffset[kFaces] = {0, tsconfig::kRefCountFace};
constexpr uint32_t kGameVt[kFaces] = {0xeb95ac, 0xeb95fc}; // the game's primary and +4 vtables
constexpr unsigned kFaceSlots[kFaces] = {19, 6};
constexpr uint8_t kArity[kFaces][19] = {{2, 0, 0, 0, 0, 0, 1, 3, 1, 1, 0, 1, 1, 2, 2, 3, 2, 1, 2}, {2, 0, 0, 1, 0, 0}};
enum : unsigned { kFramework = 0, kListenerA = 1, kListenerB = 2 };
enum : uint32_t { evSelf = 0x70, evListener = 0x71, evMark = 0x72 };

/// The allocator service (cache 0x10c95d4, guard 0x10c95d8) as a fake on the process heap, restored on exit. In game the
// service is the GeneralAllocator and the CRTs use the process heap, so a block must go back to the allocator it came
// from. The fake keeps the set of blocks it handed out; KERNEL32!HeapFree is wrapped in the original image's import table
// (its CRT's free) and in this executable's (our CRT's). A wrong free counts either way: a service block reaching a CRT's
// free, or a block the service never handed out reaching the service's free. Both sides share the process heap, so a
// wrong free is counted without corrupting anything; every test fails on a nonzero count (Check).
constexpr unsigned kMaxServiceBlocks = 1u << 14;
void *gServiceBlocks[kMaxServiceBlocks];
unsigned gServiceBlockCount = 0;
bool gServiceOverflow = false;
uint32_t gWrongFrees = 0;
bool TakeServiceBlock(void *mem)
{
    for (unsigned i = gServiceBlockCount; i-- > 0;) {
        if (gServiceBlocks[i] != mem) continue;
        gServiceBlocks[i] = gServiceBlocks[--gServiceBlockCount];
        return true;
    }
    return false;
}
void *__fastcall HeapAlloc3(void *, void *, uint32_t size)
{
    void *mem = HeapAlloc(GetProcessHeap(), 0, size ? size : 1);
    if (gServiceBlockCount < kMaxServiceBlocks) gServiceBlocks[gServiceBlockCount++] = mem;
    else gServiceOverflow = true;
    return mem;
}
void __fastcall HeapFree4(void *, void *, void *mem)
{
    if (mem && !TakeServiceBlock(mem)) ++gWrongFrees; // a CRT block freed through the service
    HeapFree(GetProcessHeap(), 0, mem);
}
using HeapFreeFn = BOOL(WINAPI *)(HANDLE, DWORD, LPVOID);
HeapFreeFn gPreviousFree[2];
BOOL WINAPI ImageCrtFree(HANDLE heap, DWORD flags, LPVOID mem)
{
    if (mem && TakeServiceBlock(mem)) ++gWrongFrees; // a service block freed by the original's CRT
    return gPreviousFree[0](heap, flags, mem);
}
BOOL WINAPI OurCrtFree(HANDLE heap, DWORD flags, LPVOID mem)
{
    if (mem && TakeServiceBlock(mem)) ++gWrongFrees; // a service block freed by our CRT
    return gPreviousFree[1](heap, flags, mem);
}
// The import table entry KERNEL32!`name` of the module at `base`.
void **KernelImportSlot(uint8_t *base, const char *name)
{
    const auto *dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(base);
    const auto *nt = reinterpret_cast<const IMAGE_NT_HEADERS32 *>(base + dos->e_lfanew);
    const IMAGE_DATA_DIRECTORY &dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    for (auto *d = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR *>(base + dir.VirtualAddress); d->Name != 0; ++d) {
        if (_stricmp(reinterpret_cast<const char *>(base + d->Name), "KERNEL32.dll") != 0) continue;
        const auto *names = reinterpret_cast<const IMAGE_THUNK_DATA32 *>(base + (d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk));
        auto *slots = reinterpret_cast<IMAGE_THUNK_DATA32 *>(base + d->FirstThunk);
        for (; names->u1.AddressOfData != 0; ++names, ++slots) {
            if (IMAGE_SNAP_BY_ORDINAL32(names->u1.Ordinal)) continue;
            const auto *byName = reinterpret_cast<const IMAGE_IMPORT_BY_NAME *>(base + names->u1.AddressOfData);
            if (std::strcmp(reinterpret_cast<const char *>(byName->Name), name) == 0) return reinterpret_cast<void **>(&slots->u1.Function);
        }
    }
    return nullptr;
}
void WriteSlot(void **slot, void *value)
{
    DWORD old;
    VirtualProtect(slot, sizeof(void *), PAGE_READWRITE, &old);
    *slot = value;
    VirtualProtect(slot, sizeof(void *), old, &old);
}
class HeapAllocatorScope {
public:
    explicit HeapAllocatorScope(difftest::Context &ctx)
        : ctx_(ctx), savedService_(*GameAddress<void *>(0x10c95d4)), savedGuard_(*GameAddress<int32_t>(0x10c95d8))
    {
        vtable_[3] = reinterpret_cast<void *>(&HeapAlloc3);
        vtable_[4] = reinterpret_cast<void *>(&HeapFree4);
        object_ = vtable_;
        *GameAddress<void *>(0x10c95d4) = &object_;
        *GameAddress<int32_t>(0x10c95d8) = INT32_MIN;
        gServiceBlockCount = 0;
        gServiceOverflow = false;
        gWrongFrees = 0;
        slots_[0] = KernelImportSlot(ctx.image.At<uint8_t>(0), "HeapFree");
        slots_[1] = KernelImportSlot(reinterpret_cast<uint8_t *>(GetModuleHandleW(nullptr)), "HeapFree");
        if (!slots_[0] || !slots_[1]) ctx.Fail("allocator scope: no HeapFree import (image %d, ours %d)", slots_[0] != nullptr, slots_[1] != nullptr);
        void *wrappers[2] = {reinterpret_cast<void *>(&ImageCrtFree), reinterpret_cast<void *>(&OurCrtFree)};
        for (int i = 0; i < 2; ++i) {
            if (!slots_[i]) continue;
            gPreviousFree[i] = reinterpret_cast<HeapFreeFn>(*slots_[i]);
            WriteSlot(slots_[i], wrappers[i]);
        }
    }
    ~HeapAllocatorScope()
    {
        for (int i = 1; i >= 0; --i)
            if (slots_[i]) WriteSlot(slots_[i], reinterpret_cast<void *>(gPreviousFree[i]));
        *GameAddress<void *>(0x10c95d4) = savedService_;
        *GameAddress<int32_t>(0x10c95d8) = savedGuard_;
    }
    HeapAllocatorScope(const HeapAllocatorScope &) = delete;
    HeapAllocatorScope &operator=(const HeapAllocatorScope &) = delete;

    // Fails the test on any wrong free so far (`what` names the test or the case).
    void Check(const char *what)
    {
        if (gWrongFrees) ctx_.Fail("%s: %u block(s) freed by the wrong allocator (service vs CRT)", what, gWrongFrees);
        if (gServiceOverflow) ctx_.Fail("%s: allocator scope's block table overflowed", what);
        gWrongFrees = 0;
        gServiceOverflow = false;
    }

private:
    difftest::Context &ctx_;
    void *vtable_[8] = {};
    void *object_ = nullptr;
    void *savedService_;
    int32_t savedGuard_;
    void **slots_[2]{};
};
int gRoute = 0;
unsigned gTrapHits = 0;
void *gCopy[kFaces][19];
void *const *gOurs[kFaces];

void *const *GameVt(unsigned f) { return shape::GameVTable(kGameVt[f]); }
void LearnOurs()
{
    if (gOurs[0]) return;
    for (unsigned f = 0; f < kFaces; ++f) gOurs[f] = shape::Ours<Mgr>(kFaceOffset).face[f];
}
uint32_t TrapHit(void *, unsigned)
{
    ++gTrapHits;
    svcfx::Ev(0x7eaf);
    return 0;
}
// Slot 6 on every route: logged, then the route's own IsDeviceConfigured.
uint32_t __fastcall LoggedSlot6(Mgr *m, void *, int32_t index)
{
    svcfx::Ev(evSelf);
    svcfx::Ev(6);
    svcfx::Ev(uint32_t(index));
    void *const own = gRoute == 1 ? gOurs[0][6] : GameVt(0)[6];
    return reinterpret_cast<uint32_t(__thiscall *)(Mgr *, int32_t)>(own)(m, index);
}
void InstallVtables(void *object)
{
    for (unsigned f = 0; f < kFaces; ++f) {
        void *const *own = gRoute == 1 ? gOurs[f] : GameVt(f);
        for (unsigned s = 0; s < kFaceSlots[f]; ++s) gCopy[f][s] = own[s];
        shape::VTableAt(object, kFaceOffset[f]) = gCopy[f];
    }
    gCopy[0][6] = reinterpret_cast<void *>(&LoggedSlot6);
}
uint32_t VtCode(unsigned f, const void *word)
{
    if (word == gCopy[f]) return 0x7c00 + f;
    if (word == GameVt(f) || word == gOurs[f]) return 0x7d00 + f;
    return shape::P(word);
}

// ---- the world ----

struct Guarded {
    uint8_t before[16];
    alignas(8) uint8_t bytes[sizeof(Mgr)];
    uint8_t after[16];
};
Guarded gBox;
Mgr *M() { return reinterpret_cast<Mgr *>(gBox.bytes); }

alignas(8) uint8_t gPrefixSaved[0x18];
char gLongPrefix[40];
const char *const kDeviceNumName = "deviceNumberKeyLongerThanSixteen";
const char *const kNames[] = {"Shadows", "Light", "TextureQualityLevel", "", "Fog", "Empty"};
const char *const kSettingNames[] = {"a", "bb", "settingNameLongerThan15", "Shadows", "x"};

// The option prefix global as a std::string (short: in its buffer; long: a pointer to static text).
void SetPrefix(uint32_t pick)
{
    auto *bytes = GameAddress<uint8_t>(kPrefixCell);
    std::memset(bytes, 0, 0x18);
    const char *text = pick % 3 == 0 ? "" : pick % 3 == 1 ? "cfg." : "optionPrefixLongerThanSixteen.";
    const uint32_t size = uint32_t(std::strlen(text));
    if (size < 16) {
        std::memcpy(bytes, text, size + 1);
        *reinterpret_cast<uint32_t *>(bytes + 0x14) = 15;
    } else {
        std::memcpy(gLongPrefix, text, size + 1);
        *reinterpret_cast<char **>(bytes) = gLongPrefix;
        *reinterpret_cast<uint32_t *>(bytes + 0x14) = 39;
    }
    *reinterpret_cast<uint32_t *>(bytes + 0x10) = size;
}

struct Cells {
    Cells()
    {
        std::memcpy(gPrefixSaved, GameAddress<uint8_t>(kPrefixCell), 0x18);
        for (unsigned i = 0; i < 4; ++i) {
            saved[i] = GameAddress<const char *>(kDeviceNumCell)[i];
            GameAddress<const char *>(kDeviceNumCell)[i] = kCellNames[i];
        }
    }
    ~Cells()
    {
        std::memcpy(GameAddress<uint8_t>(kPrefixCell), gPrefixSaved, 0x18);
        for (unsigned i = 0; i < 4; ++i) GameAddress<const char *>(kDeviceNumCell)[i] = saved[i];
    }
    // The four name cells (0x10899e0 device number, +4 device list, +8 software flag, +0xc script error code) get the test's names.
    inline static const char *const kCellNames[4] = {kDeviceNumName, "devList", "softwareFlagKeyName", "scriptErrorCode"};
    const char *saved[4];
};

void PushText(Blob &b, const char *text)
{
    const size_t n = std::strlen(text);
    b.push_back(uint32_t(n));
    for (size_t i = 0; i < n; ++i) b.push_back(uint8_t(text[i]));
}

// A string set by its layout (works for the game's vtable and ours): count, entries (key text, value vtable, payload: a
// boolean's low byte), the key text table, the cursor's index.
void DumpSet(Blob &b, const cGZPropertySetString *set)
{
    b.push_back(0x5e7);
    b.push_back(set->mRefCount);
    b.push_back(uint32_t(set->mEntries.size()));
    for (const cGZPropertyEntry &e : set->mEntries) {
        b.push_back(e.mKey);
        PushText(b, set->mKeyText.data() + e.mKey);
        const InlineAny value = InlineValue(e);
        b.push_back(shape::P(value.mVTable));
        const bool boolean = vtpair::IsTable(value.mVTable, gzany::kBooleanVTable);
        if (vtpair::IsTable(value.mVTable, gzany::kStringVTable)) {
            // A string value: its text (the payload is the counted string's address).
            const auto *text = reinterpret_cast<cIGZString *>(uintptr_t(value.mValue));
            if (text) PushText(b, VirtualCall<const char *(__thiscall *)(const void *), 5>(text));
            else b.push_back(0xdead);
            continue;
        }
        b.push_back(boolean ? (value.mValue & 0xff) : value.mValue);
    }
    b.push_back(uint32_t(set->mKeyText.size()));
    for (char c : set->mKeyText) b.push_back(uint8_t(c));
    // The cursor as an index; one left pointing into storage the entries have since moved out of (GetFirst / GetNext, then
    // a SetProperty that grew the vector) is a dangling pointer on both sides, so only its being stale is compared.
    const cGZPropertyEntry *first = set->mEntries.data();
    const cGZPropertyEntry *cursor = set->mCursor;
    if (!cursor) b.push_back(0xffffu);
    else if (cursor >= first && cursor <= first + set->mEntries.size()) b.push_back(uint32_t(cursor - first));
    else b.push_back(0xfffeu);
}

void DumpDevice(Blob &b, const Device *d)
{
    b.push_back(0xde0);
    b.push_back(d->mTag);
    b.push_back(d->mIndex);
    b.push_back(d->mErrorCode);
    b.push_back(uint32_t(d->mOptions.size()));
    for (const Option &o : d->mOptions) {
        PushText(b, o.mName.c_str());
        b.push_back(o.mSaved);
        b.push_back(o.mCurrent);
        b.push_back(uint32_t(o.mValues.size()));
    }
    DumpSet(b, &d->mVariables);
    DumpSet(b, &d->mApplied);
}

void DumpManager(Blob &b, const Mgr *m)
{
    b.push_back(VtCode(0, shape::VTableAt(const_cast<Mgr *>(m), 0)));
    b.push_back(VtCode(1, shape::VTableAt(const_cast<Mgr *>(m), 4)));
    b.push_back(m->mRefCount);
    b.push_back(uint32_t(m->mCurrentDevice));
    b.push_back(uint32_t(m->mDevices.size()));
    for (const Device *d : m->mDevices) DumpDevice(b, d);
    DumpSet(b, &m->mOverrides);
    b.push_back(m->mSettings.mObject ? 1u : 0u);
    if (m->mSettings.mObject) DumpSet(b, static_cast<const cGZPropertySetString *>(m->mSettings.mObject));
    b.push_back(svcfx::Norm(shape::P(m->mListener.mObject)));
}

// ---- random contents ----

void FillValue(std::mt19937 &r, Value &v)
{
    std::vector<Setting> *lists[] = {&v.mBooleans, &v.mUint32s, &v.mSint32s, &v.mFloats};
    for (auto *list : lists) {
        const unsigned n = r() % 3;
        for (unsigned i = 0; i < n; ++i) list->push_back({kSettingNames[r() % 5], r() % 3 ? r() % 7 : r()});
    }
}

void Prefill(std::mt19937 &r, cGZPropertySetString &set)
{
    const unsigned n = r() % 3;
    for (unsigned i = 0; i < n; ++i) {
        GZServiceString key(kSettingNames[r() % 5]);
        gz::AnyUint32 any(r() % 9);
        set.cGZPropertySetString::SetProperty(&key, &any);
    }
}

bool gHasEmpty = false; // some record has an option without values (no ApplyOptions then)

Device *MakeDevice(std::mt19937 &r, uint32_t index, bool allowEmpty)
{
    Device *d = new Device;
    d->mIndex = index;
    d->mErrorCode = r() % 3 == 0 ? r() % 3 : 0;
    d->mDevice = nullptr;
    const unsigned options = r() % 5;
    for (unsigned i = 0; i < options; ++i) {
        Option o;
        o.mName = kNames[r() % 5];
        const unsigned values = 1 + r() % 3;
        o.mValues.resize(values);
        for (Value &v : o.mValues) FillValue(r, v);
        o.mSaved = r() % values;
        o.mCurrent = r() % values;
        d->mOptions.push_back(std::move(o));
    }
    if (allowEmpty && r() % 4 == 0) {
        gHasEmpty = true;
        Option empty; // an option without values: slots 13, 14 and 16 skip it (slot 15 is never asked for it)
        empty.mName = kNames[5];
        empty.mSaved = 0;
        empty.mCurrent = 0;
        d->mOptions.push_back(std::move(empty));
    }
    Prefill(r, d->mVariables);
    Prefill(r, d->mApplied);
    return d;
}

cGZPropertySetString *gSettings = nullptr;     // the set at +0x170 at the start
cGZPropertySetString *gNextSettings = nullptr; // what the framework hands Init
std::vector<Device *> gDevices;                // every record built (freed at the end unless Shutdown freed it)

// The framework's slot 5 (clsid, iid, out): the next settings set (counted) when value[0], else nothing.
uint32_t FrameworkQuery(svcfx::Obj *self, uint32_t *args)
{
    if (!self->value[0]) return 0;
    *reinterpret_cast<void **>(uintptr_t(args[2])) = gNextSettings;
    gNextSettings->AddRef();
    return 1;
}
// The listener's slot 9 (key, value): the key's text and the value logged.
uint32_t ListenerNotify(svcfx::Obj *, uint32_t *args)
{
    svcfx::Ev(evListener);
    PushText(svcfx::gEv, reinterpret_cast<const GZServiceString *>(uintptr_t(args[0]))->c_str());
    svcfx::Ev(args[1]);
    return 0;
}

void Build(difftest::Context &ctx, uint32_t seed)
{
    std::mt19937 r(seed * 2654435761u + 7);
    svcfx::ResetAll();
    svcfx::gFrameworkIndex = kFramework;
    F(kFramework).Set(5, "ddp", 0, FrameworkQuery);
    F(kFramework).value[0] = r() % 4 != 0;
    F(kListenerA).Set(9, "pd", 0, ListenerNotify);
    F(kListenerB).Set(9, "pd", 0, ListenerNotify);
    SetPrefix(r());

    std::memset(gBox.before, 0xa5, sizeof(gBox.before));
    std::memset(gBox.after, 0x5a, sizeof(gBox.after));
    std::memset(gBox.bytes, 0xcd, sizeof(gBox.bytes));
    LearnOurs();
    if (gRoute == 1) ::new (gBox.bytes) Mgr;
    else ctx.Original<void *(__thiscall *)(void *)>(0xccdf90)(gBox.bytes);
    InstallVtables(gBox.bytes);
    Mgr *m = M();
    m->mRefCount = r() % 4;
    const unsigned devices = r() % 6 == 0 ? 0 : 1 + r() % 4;
    gDevices.clear();
    gHasEmpty = false;
    for (unsigned i = 0; i < devices; ++i) {
        gDevices.push_back(MakeDevice(r, i, seed % 4 == 1));
        m->mDevices.push_back(gDevices.back());
    }
    m->mCurrentDevice = devices ? int32_t(r() % devices) : 0;
    m->mActiveDevice = int32_t(r() % 3);
    gSettings = new cGZPropertySetString;
    gSettings->mRefCount = 2; // the test holds one
    Prefill(r, *gSettings);
    gNextSettings = new cGZPropertySetString;
    gNextSettings->mRefCount = 1;
    Prefill(r, *gNextSettings);
    m->mSettings.mObject = gSettings;
    Prefill(r, m->mOverrides);
    if (r() % 2) {
        m->mListener.mObject = reinterpret_cast<cIGZUnknown *>(&F(kListenerA));
        F(kListenerA).refs = 1001;
    }
    svcfx::AddRange(gBox.bytes, sizeof(gBox.bytes), 0x10000000);
}

// Runs the function at `rva` the route's way (the face of `this` is `face`).
template <class Fn, class... A> auto Call(difftest::Context &ctx, uint32_t rva, unsigned face, void *adapter, A... args)
{
    void *self = gBox.bytes + kFaceOffset[face];
    if (gRoute == 0) return ctx.Original<Fn>(rva)(self, args...);
    const unsigned slot = shape::SlotOf(kGameVt[face], kFaceSlots[face], rva);
    if (slot == ~0u) return reinterpret_cast<Fn>(adapter)(self, args...);
    // Route 1, and route 2 for a slot whose adapter was dropped (nothing but the game's vtable referenced it: in effect
    // through callers, docs/standalone-shape.md): our vtable's member.
    if (gRoute == 1 || !adapter) return reinterpret_cast<Fn>(gOurs[face][slot])(self, args...);
    void *const kept = gCopy[face][slot];
    gCopy[face][slot] = shape::TrapFor<TrapHit>(kArity[face][slot]);
    auto restore = [&] { gCopy[face][slot] = kept; };
    if constexpr (std::is_void_v<decltype(reinterpret_cast<Fn>(adapter)(self, args...))>) {
        reinterpret_cast<Fn>(adapter)(self, args...);
        restore();
    } else {
        auto result = reinterpret_cast<Fn>(adapter)(self, args...);
        restore();
        return result;
    }
}
#define ADAPTER(name) reinterpret_cast<void *>(&Adapters::name)
void *const kDropped = nullptr; // a slot whose adapter and hook were dropped (see Call)

// One side of the slot sequence for a seed: the blob of everything observed.
Blob RunSlots(difftest::Context &ctx, uint32_t seed, bool withShutdown)
{
    Build(ctx, seed);
    Mgr *m = M();
    std::mt19937 r(seed ^ 0x51ab1e);
    Blob b;
    difftest::FreeRecorder frees;
    const unsigned steps = 4 + r() % 10;
    for (unsigned step = 0; step < steps; ++step) {
        const unsigned count = unsigned(m->mDevices.size());
        unsigned op = r() % 14;
        if (((op >= 1 && op <= 3) || op == 13) && !count) op = 4; // these index the record vector unchecked
        if ((op == 2 || op == 3 || op == 13) && gHasEmpty) op = 6;
        if ((op == 6 || op == 7 || op == 8) && !count) op = 9;
        const uint32_t index = count ? r() % count : 0;
        const char *name = kNames[r() % 6];
        b.push_back(evMark);
        b.push_back(op);
        switch (op) {
        case 0:
            b.push_back(Call<uint8_t(__thiscall *)(void *)>(ctx, 0xcd1ab0, 0, kDropped));
            break;
        case 1:
            b.push_back(Call<uint8_t(__thiscall *)(void *, int32_t)>(ctx, 0xcd1be0, 0, kDropped, int32_t(index)));
            break;
        case 2:
            if (!m->mSettings.mObject) break;
            Call<void(__thiscall *)(void *, int32_t)>(ctx, 0xccf880, 0, kDropped, int32_t(index));
            break;
        case 3:
            if (!m->mSettings.mObject) break;
            Call<void(__thiscall *)(void *, int32_t)>(ctx, 0xccf8e0, 0, kDropped, int32_t(index));
            break;
        case 4: {
            // Out of range now and then: only slot 13 runs with it (it checks), the others get a valid one back first.
            const int32_t current = r() % 5 == 0 ? int32_t(count + r() % 2) : int32_t(index);
            Call<void(__thiscall *)(void *, int32_t)>(ctx, 0x7c4ff0, 0, ADAPTER(SetCurrentDevice), current);
            b.push_back(uint32_t(m->mCurrentDevice));
            if (m->mSettings.mObject)
                Call<void(__thiscall *)(void *, const char *, uint32_t)>(ctx, 0xcd5110, 0, kDropped, name, r() % 4);
            if (uint32_t(m->mCurrentDevice) >= count) m->mCurrentDevice = int32_t(index);
            break;
        }
        case 5:
            if (!m->mSettings.mObject) break;
            Call<void(__thiscall *)(void *, const char *, uint32_t)>(ctx, 0xcd5110, 0, kDropped, name, r() % 4);
            break;
        case 6: {
            uint32_t out = 0xdeadbeef;
            Call<void(__thiscall *)(void *, const char *, uint32_t *)>(ctx, 0xcd1560, 0, kDropped, name, &out);
            b.push_back(out);
            break;
        }
        case 7: {
            uint32_t out = 0xdeadbeef;
            Call<void(__thiscall *)(void *, const char *, uint32_t *)>(ctx, 0xcd1650, 0, kDropped, name, &out);
            b.push_back(out);
            break;
        }
        case 8: {
            // Never for the option without values (the original reads past its values).
            const char *option = kNames[r() % 5];
            gz::AnyUint32 out(0x5555);
            b.push_back(Call<uint8_t(__thiscall *)(void *, const char *, const char *, void *)>(
                ctx, 0xcd1740, 0, kDropped, option, kSettingNames[r() % 5], &out));
            b.push_back(out.mValue);
            break;
        }
        case 9: {
            const unsigned pick = r() % 3;
            void *listener = pick == 0 ? nullptr : pick == 1 ? &F(kListenerA) : &F(kListenerB);
            Call<void(__thiscall *)(void *, void *)>(ctx, 0xcd4ec0, 0, kDropped, listener);
            break;
        }
        case 10:
            Call<void(__thiscall *)(void *, const char *, uint32_t)>(ctx, 0xcd1a10, 0, kDropped, name, r());
            break;
        case 11: {
            const uint32_t ids[] = {Mgr::kInterfaceId, 1, 0x12345, Mgr::kClassId};
            const unsigned face = r() % 2;
            void *out = reinterpret_cast<void *>(uintptr_t(0x77));
            const uint32_t id = ids[r() % 4];
            const uint32_t rva = face ? 0xcd3ce7 : 0xcd3cc0;
            void *adapter = kDropped;
            b.push_back(Call<uint8_t(__thiscall *)(void *, uint32_t, void **)>(ctx, rva, face, adapter, id, &out));
            b.push_back(svcfx::NormOut(shape::P(out), 0x77)); // left as set, or the object
            break;
        }
        case 12:
            if (!m->mSettings.mObject || !count) break;
            m->mCurrentDevice = int32_t(index);
            Call<void(__thiscall *)(void *, const char *, uint32_t)>(ctx, 0xcd5110, 0, kDropped, kNames[r() % 5], r() % 3);
            break;
        default:
            if (!m->mSettings.mObject) break;
            Call<void(__thiscall *)(void *, int32_t)>(ctx, 0xccf880, 0, kDropped, int32_t(index));
            break;
        }
        DumpManager(b, m);
    }
    if (withShutdown) {
        b.push_back(Call<uint8_t(__thiscall *)(void *)>(ctx, 0xcd5540, 0, kDropped));
        DumpManager(b, m);
        for (Device *d : gDevices) b.push_back(frees.Freed(d));
    }
    frees.Stop();
    // Every set's count and contents at the end, and the fakes.
    DumpSet(b, gSettings);
    DumpSet(b, gNextSettings);
    svcfx::CaptureFakes(b, kValueKinds);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    b.push_back(gTrapHits);

    // Teardown (not compared): the records, the manager, the sets.
    if (!withShutdown)
        for (Device *d : gDevices) delete d;
    m->mDevices.clear();
    m->mSettings.mObject = nullptr;
    m->mListener.mObject = nullptr;
    ctx.Original<void(__thiscall *)(void *)>(0xccea70)(gBox.bytes);
    delete gSettings;
    delete gNextSettings;
    return b;
}

void Compare(difftest::Context &ctx, const char *what, uint32_t seed, const Blob &a, const Blob &b)
{
    if (a == b) return;
    size_t i = 0;
    while (i < a.size() && i < b.size() && a[i] == b[i]) ++i;
    ctx.Fail("%s seed %u route %d: differs at %zu of %zu/%zu (orig %08x ours %08x)", what, seed, gRoute, i, a.size(), b.size(),
             i < a.size() ? a[i] : 0, i < b.size() ? b[i] : 0);
}

} // namespace

DIFF_TEST(ConfigManager_Slots, 0xcd5110)
{
    HeapAllocatorScope allocator(ctx);
    svcfx::Globals globals;
    globals.Set(kFrameworkCell, &F(kFramework)); // the service object Init asks (RZFramework reads this cell)
    Cells cells;
    for (uint32_t seed = 0; seed < 400; ++seed) {
        const bool shutdown = seed % 3 == 0;
        gRoute = 0;
        gTrapHits = 0;
        const Blob original = RunSlots(ctx, seed, shutdown);
        for (int route = 1; route <= 2; ++route) {
            gRoute = route;
            gTrapHits = 0;
            const Blob ours = RunSlots(ctx, seed, shutdown);
            Compare(ctx, "slots", seed, original, ours);
            ++ctx.cases;
        }
    }
    gRoute = 0;
    allocator.Check("slots");
}

// ---- the device record's helpers, called directly ----

namespace {

Blob RunDevice(difftest::Context &ctx, uint32_t seed, bool original)
{
    std::mt19937 r(seed * 977 + 3);
    svcfx::ResetAll();
    SetPrefix(r());
    Blob b;
    Device *d = MakeDevice(r, r() % 5, false);
    Device *other = MakeDevice(r, 7, false);
    cGZPropertySetString *target = new cGZPropertySetString;
    Prefill(r, *target);
    const unsigned steps = 1 + r() % 6;
    for (unsigned step = 0; step < steps; ++step) {
        unsigned op = r() % 7;
        b.push_back(evMark);
        b.push_back(op);
        switch (op) {
        case 6: {
            // The script's fill, on both sides: the boolean property command's reallocating insert (0xccd500, called by
            // 0xccfca0), which copies the name with 0x315060 into an allocator-service block and only the value's low
            // byte (the rest is the new block's: booleans are dumped and applied by that byte). The record's destructor
            // below then frees the name: through the service on both sides, or the allocator scope counts a wrong free.
            if (d->mOptions.empty() || d->mOptions[0].mValues.empty()) break;
            Value &v = d->mOptions[0].mValues[r() % d->mOptions[0].mValues.size()];
            std::vector<Setting> *list = &v.mBooleans;
            const Setting source{kSettingNames[r() % 5], r() % 7};
            Setting *where = list->data() + (list->empty() ? 0 : r() % (list->size() + 1));
            ctx.Original<void *(__thiscall *)(void *, Setting *, const Setting *)>(0xccd500)(list, where, &source);
            break;
        }
        case 0: {
            if (d->mOptions.empty() || d->mOptions[0].mValues.empty()) break;
            const Value *v = &d->mOptions[0].mValues[r() % d->mOptions[0].mValues.size()];
            if (original) ctx.Original<void(__thiscall *)(const void *, void *)>(0xccefa0)(v, target);
            else v->ApplyTo(target);
            break;
        }
        case 1: {
            const bool saved = r() % 2;
            if (original) ctx.Original<void(__thiscall *)(void *, uint32_t)>(0xccf4f0)(d, saved ? 1u : 0u);
            else d->ApplyOptions(saved);
            break;
        }
        case 2:
            if (original) ctx.Original<void(__thiscall *)(const void *, void *)>(0xcd47d0)(d, target);
            else d->SetDeviceNumber(target);
            break;
        case 3:
            if (original) ctx.Original<void(__thiscall *)(void *, void *)>(0xcd5490)(d, target);
            else d->CopyAppliedSettings(target);
            break;
        case 4:
            if (original) ctx.Original<void(__thiscall *)(void *, void *)>(0xcd4f00)(d, target);
            else d->CopyScriptVariables(target);
            break;
        default:
            if (original) ctx.Original<void(__cdecl *)(void *, void *)>(0xccf930)(&other->mApplied, &d->mVariables);
            else tsconfig::CopyProperties(&other->mApplied, &d->mVariables);
            break;
        }
        DumpDevice(b, d);
        DumpSet(b, target);
    }
    // The record's destructor: the sizes of the blocks it frees.
    {
        difftest::FreeRecorder frees;
        if (original) ctx.Original<void(__thiscall *)(void *)>(0xcce860)(d);
        else d->~Device();
        frees.Stop();
        size_t sizes[256];
        const size_t n = frees.SortedSizes(sizes, 256);
        b.push_back(uint32_t(n));
        for (size_t i = 0; i < n; ++i) b.push_back(uint32_t(sizes[i]));
    }
    ::operator delete(d, sizeof(Device));
    delete other;
    delete target;
    return b;
}

} // namespace

DIFF_TEST(ConfigManager_Device, 0xccf4f0)
{
    HeapAllocatorScope allocator(ctx);
    Cells cells;
    for (uint32_t seed = 0; seed < 600; ++seed) {
        const Blob original = RunDevice(ctx, seed, true);
        const Blob ours = RunDevice(ctx, seed, false);
        gRoute = 0;
        Compare(ctx, "device", seed, original, ours);
        allocator.Check("device");
        ++ctx.cases;
    }
}

// ---- construction, destruction, the factory ----

namespace {

// The manager's bytes with the vtable words coded: the two faces, the cRZString and cRZTextFile vtables (the game's on both
// sides: hook-shaped classes), the overrides set's (the game's or ours).
Blob Bytes(const uint8_t *object)
{
    Blob b;
    for (uint32_t off = 0; off < sizeof(Mgr); off += 4) {
        uint32_t w;
        std::memcpy(&w, object + off, 4);
        if (off == 0 || off == 4) {
            const void *word = reinterpret_cast<const void *>(uintptr_t(w));
            const unsigned f = off / 4;
            w = (word == GameVt(f) || word == gOurs[f]) ? 0x7d00 + f : w;
        } else if (off == 0x14c) {
            const void *word = reinterpret_cast<const void *>(uintptr_t(w));
            static void *ourSetVt = [] {
                cGZPropertySetString s;
                return shape::VTableAt(&s, 0);
            }();
            w = (word == GameAddress<void>(cGZPropertySetString::kOriginalVTable) || word == ourSetVt) ? 0x5e70 : w;
        }
        b.push_back(w);
    }
    return b;
}

// Fills a built manager with heap state for the destructor: strings, options, overrides, counted fakes, a record vector.
void FillForDestructor(std::mt19937 &r, Mgr *m)
{
    m->mLogPath.mString.FromChar(r() % 2 ? "short" : "a log path longer than sixteen characters");
    m->mLine.mString.FromChar(r() % 2 ? "" : "another line longer than sixteen characters");
    const unsigned options = r() % 3;
    for (unsigned i = 0; i < options; ++i) {
        Option o;
        o.mName = kNames[r() % 5];
        o.mValues.resize(r() % 3);
        for (Value &v : o.mValues) FillValue(r, v);
        o.mSaved = 0;
        o.mCurrent = 0;
        m->mOptions.push_back(std::move(o));
    }
    Prefill(r, m->mOverrides);
    if (r() % 2) m->mSettings.mObject = reinterpret_cast<cIGZPropertySetString *>(&F(kListenerA));
    if (r() % 2) m->mListener.mObject = reinterpret_cast<cIGZUnknown *>(&F(kListenerB));
    const unsigned records = r() % 4;
    for (unsigned i = 0; i < records; ++i) m->mDevices.push_back(reinterpret_cast<Device *>(uintptr_t(0x1000 + i)));
}

} // namespace

DIFF_TEST(ConfigManager_Lifetime, 0xccdf90)
{
    HeapAllocatorScope allocator(ctx);
    LearnOurs();
    // The constructor: the original's bytes against ours, on a buffer filled alike. The words the original's constructor
    // leaves as they were (they differ between fills) are what the factory's heap block held: not compared there.
    std::vector<bool> untouched(sizeof(Mgr) / 4, false);
    Blob firstFill;
    for (uint8_t fill : {uint8_t(0xcd), uint8_t(0x00), uint8_t(0x5a)}) {
        alignas(8) static uint8_t a[sizeof(Mgr)], b[sizeof(Mgr)];
        std::memset(a, fill, sizeof(a));
        std::memset(b, fill, sizeof(b));
        ctx.Original<void *(__thiscall *)(void *)>(0xccdf90)(a);
        Mgr *ours = ::new (b) Mgr;
        if (!vtpair::SameWords(Bytes(a), Bytes(b))) ctx.Fail("constructor bytes differ (fill %02x)", fill);
        const Blob words = Bytes(a);
        if (firstFill.empty()) firstFill = words;
        for (size_t i = 0; i < words.size(); ++i) untouched[i] = untouched[i] || words[i] != firstFill[i];
        ctx.Original<void(__thiscall *)(void *)>(0xccea70)(a);
        ours->~Mgr();
        ++ctx.cases;
    }
    // The factory: a new object of the size, built; freed through slot 3 of the +4 face.
    {
        void *orig = ctx.Original<void *(__cdecl *)()>(0xcd0360)();
        Mgr *ours = Mgr::Create();
        if (!orig || !ours) ctx.Fail("factory returned null");
        else {
            const Blob x = Bytes(static_cast<uint8_t *>(orig));
            const Blob y = Bytes(reinterpret_cast<uint8_t *>(ours));
            Blob xs = x, ys = y;
            for (size_t i = 0; i < xs.size(); ++i)
                if (untouched[i]) xs[i] = ys[i] = 0;
            for (size_t i = 0; i < xs.size(); ++i)
                if (!vtpair::Same(xs[i], ys[i])) {
                    ctx.Fail("factory object bytes differ at +0x%zx (orig %08x ours %08x)", i * 4, xs[i], ys[i]);
                    break;
                }
            difftest::FreeRecorder frees;
            ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0xccef62)(static_cast<uint8_t *>(orig) + 4, 1);
            frees.Stop();
            const bool origFreed = frees.Freed(orig);
            difftest::FreeRecorder frees2;
            rz::cRZUnknown *face = ours;
            VirtualCall<void *(__thiscall *)(void *, uint32_t), 3>(face, 1u);
            frees2.Stop();
            if (origFreed != frees2.Freed(ours) || !origFreed) ctx.Fail("factory object not freed alike");
        }
        ++ctx.cases;
    }
    // The destructor on a filled object: the original's deleting destructor 0xccef70 (flags 0), ours through slot 3 of our
    // +4 face (the deleting destructor; 0xccef62 is the game's adjustor to 0xccef70) on our object and on a game-built one.
    // Compared: the freed sizes, the fakes' counts and events.
    for (uint32_t seed = 0; seed < 120; ++seed) {
        Blob results[3];
        for (int side = 0; side < 3; ++side) {
            std::mt19937 r(seed * 31 + 5);
            svcfx::ResetAll();
            svcfx::gEv.reserve(1 << 12); // the fakes' log never grows (and frees) inside the FreeRecorder window
            alignas(8) static uint8_t buffer[sizeof(Mgr)];
            std::memset(buffer, 0xcd, sizeof(buffer));
            if (side == 1) ::new (buffer) Mgr;
            else ctx.Original<void *(__thiscall *)(void *)>(0xccdf90)(buffer);
            Mgr *m = reinterpret_cast<Mgr *>(buffer);
            FillForDestructor(r, m);
            difftest::FreeRecorder frees;
            switch (side) {
            case 0: ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0xccef70)(buffer, 0); break;
            case 1: VirtualCall<void *(__thiscall *)(void *, uint32_t), 3>(static_cast<rz::cRZUnknown *>(m), 0u); break;
            default: // our +4 face's slot 3 on the game-built object
                reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(gOurs[1][3])(buffer + 4, 0u);
                break;
            }
            frees.Stop();
            Blob &out = results[side];
            size_t sizes[256];
            const size_t n = frees.SortedSizes(sizes, 256);
            out.push_back(uint32_t(n));
            for (size_t i = 0; i < n; ++i) out.push_back(uint32_t(sizes[i]));
            svcfx::CaptureFakes(out);
            out.insert(out.end(), svcfx::gEv.begin(), svcfx::gEv.end());
        }
        for (int side = 1; side < 3; ++side)
            if (results[side] != results[0]) ctx.Fail("destructor seed %u side %d differs", seed, side);
        ++ctx.cases;
    }
    allocator.Check("lifetime");
}

// ---- the detection helpers and the active device ----
//
// A manager (ours, built alike on both sides: the functions read and write data members only) with records that carry the
// detection's results: 17 machine strings (11 the driver text, 12 the card name, 13 the PCI text the ids are read from), 16
// numbers, a device fake whose slot 16 hands an info fake whose slot 22 hands a property set (the software flag in it as a
// boolean, a uint32 or absent). Random sequences of ResetForDetection 0xccf290, BuildDescription 0xcd4f20,
// RestoreSavedOptions 0xcd3cf0, Description 0xcd1550, SetActiveDevice 0xcd4880 and RestoreActiveDevice 0xcd2a80, the
// original by RVA on one side, our members on the other; after each, every record's fields, the manager's active device and
// flag, the settings set and the fakes' events.
//
// RestoreActiveDevice's saved sets are the settings set SetActiveDevice wrote, or one built here: the device number (a
// sint32, a uint32 or absent) and the list text ("count;" then one ';'-terminated segment per device: a record's
// description, or six ';'-separated fields "number;card name;...", the description's shape; the image's field delimiter
// is ';' as well). Inputs stay inside what the original survives:
// - the number stays in [0, count) whenever the list's count parses: past it the separator search falls through to the
//   ORIGINAL-BUG path (the position left at a stack address), where both sides throw from the substring (different
//   exception objects);
// - every segment has six fields, so the number field the original scans with a string conversion into a 4-byte integer
//   (ORIGINAL-BUG, src: ScanTokenInto) is at most 3 characters: a longer one overwrites the original's caller's stack.

namespace {

constexpr unsigned kDeviceFake = 3; // fakes 3..6 the devices, 7..10 their info objects
constexpr unsigned kInfoFake = 7;
constexpr unsigned kRecords = 4;
const char *const kCards[] = {"Card One", "card one", "Other;Card", "CARD TWO", ""};
// Descriptions in BuildDescription's shape: six fields, the first a short number (see MakeSaved).
const char *const kDescriptions[] = {"1;Card One;10de;0421;3;drv", "0;a card name longer than sixteen;0;0;0;", "2; x;1;1;1;d"};

struct DetectWorld {
    Mgr *m = nullptr;
    alignas(8) uint8_t buffer[sizeof(Mgr)];
    cGZPropertySetString *props[kRecords] = {};
    cGZPropertySetString *saved = nullptr;
};

void PushMachineString(Device *d, const std::string &text)
{
    tsconfig::StringMember s;
    s.mString.FromChar(text.c_str());
    d->mMachine.PushBackAny(s.mString);
}

std::string HexText(std::mt19937 &r)
{
    static const char kChars[] = "0123456789abcdefABCDEFxz&_";
    const unsigned length = r() % 4 == 0 ? r() % 0x1b : 0x1b + r() % 12;
    std::string s;
    for (unsigned i = 0; i < length; ++i) s.push_back(kChars[r() % (r() % 5 ? 22 : 26)]);
    return s;
}

void BuildDetectWorld(std::mt19937 &r, DetectWorld &w)
{
    w.m = ::new (w.buffer) Mgr;
    Mgr *m = w.m;
    m->mActiveDevice = int32_t(r() % 5) - 1;
    m->mActiveSoftware = uint8_t(r() % 2);
    auto *settings = new cGZPropertySetString;
    settings->mRefCount = 1;
    Prefill(r, *settings);
    m->mSettings.mObject = settings;
    const unsigned count = 1 + r() % kRecords;
    for (unsigned i = 0; i < count; ++i) {
        Device *d = MakeDevice(r, i, false);
        for (unsigned k = 0; k < 17; ++k) {
            std::string text = "m" + std::to_string(k);
            if (k == 11) text = r() % 3 ? "driver 1.2" : "a driver text longer than sixteen";
            if (k == 12) text = kCards[r() % 5];
            if (k == 13) text = HexText(r);
            PushMachineString(d, text);
        }
        for (unsigned k = 0; k < 16; ++k) d->mNumbers.push_back(float(int32_t(r() % 20000) - 2000) / 7.0f);
        d->mOptionIndex = int32_t(r());
        d->mValueIndex = int32_t(r());
        d->mVendorId = r();
        d->mDeviceId = r();
        d->mCardFound = uint8_t(r() % 2);
        d->mText40 = r() % 2 ? "t40" : "";
        d->mCardVendor = r() % 2 ? "vendor text longer than sixteen" : "v";
        d->mCardName = r() % 2 ? "name" : "";
        d->mText88 = "old 88";
        d->mDescription = kDescriptions[r() % 3];
        const unsigned pick = r() % 4;
        d->mDevice = pick == 0 ? nullptr : &F(kDeviceFake + i);
        auto *props = new cGZPropertySetString;
        props->mRefCount = 1;
        GZServiceString key(Cells::kCellNames[2]);
        if (r() % 3 == 0) {
            gz::AnyBoolean flag(uint8_t(r() % 2));
            props->cGZPropertySetString::SetProperty(&key, &flag);
        } else if (r() % 2) {
            gz::AnyUint32 flag(r() % 3);
            props->cGZPropertySetString::SetProperty(&key, &flag);
        }
        w.props[i] = props;
        F(kDeviceFake + i).Set(16, 0, &F(kInfoFake + i));
        F(kInfoFake + i).Set(22, 0, props);
        m->mDevices.push_back(d);
    }
}

// A saved set for RestoreActiveDevice (see above).
cGZPropertySetString *MakeSaved(std::mt19937 &r, const Mgr *m)
{
    auto *set = new cGZPropertySetString;
    set->mRefCount = 1;
    const unsigned records = unsigned(m->mDevices.size());
    const unsigned count = r() % 6 == 0 ? 0 : 1 + r() % (records + 1);
    const int32_t number = count ? int32_t(r() % count) : int32_t(r() % 3);
    const unsigned numberKind = r() % 6;
    if (numberKind != 0) {
        GZServiceString key(Cells::kCellNames[0]);
        if (numberKind == 1) {
            gz::AnyUint32 any{uint32_t(number)};
            set->cGZPropertySetString::SetProperty(&key, &any);
        } else {
            gz::AnySint32 any(number);
            set->cGZPropertySetString::SetProperty(&key, &any);
        }
    }
    const unsigned listKind = r() % 8;
    if (listKind != 0) {
        std::string text = listKind == 1 ? "x" : std::to_string(count);
        text.push_back(';');
        for (unsigned i = 0; i < count; ++i) {
            const unsigned kind = r() % 3;
            const Device *d = m->mDevices[r() % records];
            if (kind == 0) text += d->mDescription;
            else {
                // Six fields like a description; the number field 0 to 3 characters (see ScanTokenInto). A control character
                // is the only text that scans to a small index (the original's index branch).
                const char *const numbers[] = {"0", "1", "2", "3", " 1", "12x", "", "\x01", "\x02", "\x03", "\x01\x01"};
                text += numbers[r() % 11];
                text.push_back(';');
                const std::string card = kCards[r() % 5];
                text += kind == 1 ? card.substr(0, card.find(';')) : std::string("unknown card");
                text += ";a;b;c;";
                text += r() % 2 ? "driver" : "";
            }
            text.push_back(';');
        }
        GZServiceString key(Cells::kCellNames[1]);
        if (listKind == 2) {
            gz::AnyUint32 any(5);
            set->cGZPropertySetString::SetProperty(&key, &any);
        } else {
            gz::AnyString any(text.c_str());
            set->cGZPropertySetString::SetProperty(&key, &any);
        }
    }
    return set;
}

void DumpRecord(Blob &b, const Device *d)
{
    DumpDevice(b, d);
    b.push_back(uint32_t(d->mOptionIndex));
    b.push_back(uint32_t(d->mValueIndex));
    b.push_back(d->mVendorId);
    b.push_back(d->mDeviceId);
    b.push_back(d->mCardFound);
    for (const std::string *s : {&d->mText40, &d->mCardVendor, &d->mCardName, &d->mText88, &d->mDescription})
        PushText(b, s->c_str());
    b.push_back(uint32_t(d->mMachine.Count()));
}

Blob RunDetect(difftest::Context &ctx, uint32_t seed, bool original)
{
    std::mt19937 r(seed * 7919 + 11);
    svcfx::ResetAll();
    SetPrefix(r());
    DetectWorld w;
    BuildDetectWorld(r, w);
    Mgr *m = w.m;
    Blob b;
    const unsigned steps = 1 + r() % 8;
    for (unsigned step = 0; step < steps; ++step) {
        const unsigned op = r() % 6;
        Device *d = m->mDevices[r() % m->mDevices.size()];
        b.push_back(evMark);
        b.push_back(op);
        switch (op) {
        case 0:
            if (original) ctx.Original<void(__thiscall *)(void *)>(0xccf290)(d);
            else d->ResetForDetection();
            break;
        case 1:
            if (original) ctx.Original<void(__thiscall *)(void *)>(0xcd4f20)(d);
            else d->BuildDescription();
            break;
        case 2: {
            // The settings set (option keys SetOptionValue-style are in it after ApplyOptions) or a fresh one.
            cGZPropertySetString *saved = new cGZPropertySetString;
            saved->mRefCount = 1;
            Prefill(r, *saved);
            const unsigned keys = r() % 5;
            for (unsigned k = 0; k < keys; ++k) {
                std::string name = r() % 4 ? std::string(OptionPrefixText()) : std::string("zz");
                if (r() % 3 == 0)
                    for (char &c : name) c = char(std::toupper(uint8_t(c)));
                name += kNames[r() % 6];
                GZServiceString key(name.c_str());
                if (r() % 4) {
                    gz::AnyUint32 any(r() % 4);
                    saved->cGZPropertySetString::SetProperty(&key, &any);
                } else {
                    gz::AnySint32 any(3);
                    saved->cGZPropertySetString::SetProperty(&key, &any);
                }
            }
            if (original) ctx.Original<void(__thiscall *)(void *, void *)>(0xcd3cf0)(d, saved);
            else d->RestoreSavedOptions(saved);
            DumpSet(b, saved);
            delete saved;
            break;
        }
        case 3: {
            const std::string *text = original ? ctx.Original<std::string *(__thiscall *)(void *)>(0xcd1550)(d)
                                               : d->Description();
            b.push_back(text == &d->mDescription);
            break;
        }
        case 4: {
            const unsigned pick = r() % (kRecords + 1);
            void *device = pick == kRecords ? reinterpret_cast<void *>(uintptr_t(0x4321)) : &F(kDeviceFake + pick);
            if (original) ctx.Original<void(__thiscall *)(void *, void *)>(0xcd4880)(m, device);
            else m->cTSConfigurationManager::SetActiveDevice(device); // adapter dropped: the member
            break;
        }
        default: {
            cGZPropertySetString *saved = r() % 3 == 0 ? nullptr : MakeSaved(r, m);
            cIGZPropertySetString *from = saved ? saved : m->mSettings.mObject;
            if (original) ctx.Original<void(__thiscall *)(void *, void *)>(0xcd2a80)(m, from);
            else m->RestoreActiveDevice(from);
            b.push_back(uint32_t(m->mActiveDevice));
            b.push_back(m->mActiveSoftware);
            delete saved;
            break;
        }
        }
        for (const Device *each : m->mDevices) DumpRecord(b, each);
        b.push_back(uint32_t(m->mActiveDevice));
        b.push_back(m->mActiveSoftware);
        DumpSet(b, static_cast<const cGZPropertySetString *>(m->mSettings.mObject));
    }
    svcfx::CaptureFakes(b);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    for (Device *each : m->mDevices) delete each;
    m->mDevices.clear();
    m->~Mgr();
    for (cGZPropertySetString *props : w.props) delete props;
    return b;
}

} // namespace

DIFF_TEST(ConfigManager_Detection, 0xcd2a80)
{
    HeapAllocatorScope allocator(ctx);
    Cells cells;
    for (uint32_t seed = 0; seed < 800; ++seed) {
        const Blob original = RunDetect(ctx, seed, true);
        const Blob ours = RunDetect(ctx, seed, false);
        gRoute = 0;
        Compare(ctx, "detect", seed, original, ours);
        ++ctx.cases;
    }
    allocator.Check("detect");
}

// ---- slot 5: the detection and configuration ----
//
// The Slots world (Build: a manager with records, a settings set, the framework fake), run through slot 5 0xcd4270 on the
// three routes. The framework (service object cell 0x10c9378) hands the next settings set to Init and a device enumerator
// fake (slot 23 the count, 24 a device fake); each device fake's slot 16 hands an info fake whose slot 22 hands a property
// set; slot 25 (release) is logged. The three callees with a world of their own (DetectProcessor 0xcd0600, the configuration
// script 0xcd3550, WriteConfigLog 0xcd2190: registry, script files and the log file behind them) are redirected on both
// sides to fakes that log their arguments and, from one generator seeded alike on each side, fill the record the way their
// originals' results are read: 17 machine strings and 16 numbers (DetectProcessor), options with values, the error code
// and the software flag in the record's variables (the script; it never throws, see FakeScript). The next settings
// set carries option keys, the software flag and a saved device number and list. Compared after the call: the manager
// (records with every field, sets), the old records freed (Shutdown, through slot 4), each info set, and the event logs.

namespace {

constexpr unsigned kEnumFake = 3;     // the device enumerator
constexpr unsigned kDevFake = 4;      // 4..7 the devices
constexpr unsigned kDevInfoFake = 8;  // 8..11 their info objects
constexpr unsigned kMaxDevices = 4;
enum : uint32_t { evDetect = 0xd0, evScript = 0xd1, evLog = 0xd2 };

std::mt19937 gFakeRng;
cGZPropertySetString *gInfoSets[kMaxDevices];

// A 5-byte jump from an original function's entry to a fake, for the life of the object.
struct EntryRedirect {
    uint8_t *site;
    uint8_t saved[5];
    DWORD protection;
    EntryRedirect(uint32_t rva, const void *target) : EntryRedirect(GameAddress<uint8_t>(rva), target) {}
    // Our own function's entry (the route that runs our code reaches the script and the log through direct calls).
    EntryRedirect(const void *entry, const void *target) : EntryRedirect(const_cast<uint8_t *>(static_cast<const uint8_t *>(entry)), target) {}
    EntryRedirect(uint8_t *entry, const void *target) : site(entry)
    {
        std::memcpy(saved, site, 5);
        VirtualProtect(site, 5, PAGE_EXECUTE_READWRITE, &protection);
        const int32_t relative = int32_t(reinterpret_cast<uintptr_t>(target) - reinterpret_cast<uintptr_t>(site) - 5);
        site[0] = 0xe9;
        std::memcpy(site + 1, &relative, 4);
        FlushInstructionCache(GetCurrentProcess(), site, 5);
    }
    ~EntryRedirect()
    {
        std::memcpy(site, saved, 5);
        FlushInstructionCache(GetCurrentProcess(), site, 5);
        DWORD ignored;
        VirtualProtect(site, 5, protection, &ignored);
    }
    EntryRedirect(const EntryRedirect &) = delete;
    EntryRedirect &operator=(const EntryRedirect &) = delete;
};

// 0xcd0600 (__thiscall on the record: index, device).
void __fastcall FakeDetect(Device *record, void *, int32_t index, void *device)
{
    svcfx::Ev(evDetect);
    svcfx::Ev(uint32_t(index));
    svcfx::Ev(svcfx::Norm(shape::P(device)));
    std::mt19937 &r = gFakeRng;
    for (unsigned k = 0; k < 17; ++k) {
        std::string text = "m" + std::to_string(k);
        if (k == 11) text = r() % 3 ? "driver 1.2" : "a driver text longer than sixteen";
        if (k == 12) text = kCards[r() % 5];
        if (k == 13) text = HexText(r);
        PushMachineString(record, text);
    }
    for (unsigned k = 0; k < 16; ++k) record->mNumbers.push_back(float(int32_t(r() % 20000) - 2000) / 7.0f);
    record->mFlags = r() % 16;
}

// 0xcd3550 (__thiscall on the manager: the record).
void __fastcall FakeScript(Mgr *, void *, Device *record)
{
    svcfx::Ev(evScript);
    svcfx::Ev(record->mIndex);
    std::mt19937 &r = gFakeRng;
    const unsigned options = r() % 4;
    for (unsigned i = 0; i < options; ++i) {
        Option o;
        o.mName = kNames[r() % 5];
        // Three values always: RestoreSavedOptions takes the saved index (here 0-2) unchecked, and ApplyOptions then reads it.
        const unsigned values = 3;
        o.mValues.resize(values);
        for (Value &v : o.mValues) FillValue(r, v);
        o.mSaved = r() % values;
        o.mCurrent = r() % values;
        record->mOptions.push_back(std::move(o));
    }
    const unsigned code = r() % 5;
    if (code < 4) {
        GZServiceString key(Cells::kCellNames[3]);
        gz::AnyUint32 any(code < 2 ? 0u : code - 1);
        record->mVariables.cGZPropertySetString::SetProperty(&key, &any);
    }
    if (r() % 3) {
        GZServiceString key(Cells::kCellNames[2]);
        gz::AnyBoolean any(uint8_t(r() % 2));
        record->mVariables.cGZPropertySetString::SetProperty(&key, &any);
    }
    // Never throws: an exception thrown here does not unwind through the original's frames in the harness (it leaves the
    // process as an unhandled 0xe06d7363), so the catch (...) around the script is untested.
}

// 0xcd2190 (__thiscall on the manager).
void __fastcall FakeLog(Mgr *m, void *)
{
    svcfx::Ev(evLog);
    svcfx::Ev(uint32_t(m->mDevices.size()));
}

// The framework's slot 5 (clsid, iid, out): the next settings set for Init (when value[0]), the enumerator for its clsid.
uint32_t DetectFrameworkQuery(svcfx::Obj *self, uint32_t *args)
{
    void **out = reinterpret_cast<void **>(uintptr_t(args[2]));
    if (args[0] == 0x85522803) {
        *out = &F(kEnumFake);
        ++F(kEnumFake).refs;
        return 1;
    }
    if (!self->value[0]) return 0;
    *out = gNextSettings;
    gNextSettings->AddRef();
    return 1;
}
// The enumerator's slot 24 (index): that device's fake.
uint32_t EnumDeviceAt(svcfx::Obj *, uint32_t *args) { return svcfx::P(&F(kDevFake + args[0])); }

// The next settings set's contents for slot 5: option keys, the software flag, a saved device number and list (six-field
// segments, the number field short: see RunDetect's notes on what the original survives).
void FillNextSettings(std::mt19937 &r, unsigned devices)
{
    cGZPropertySetString &set = *gNextSettings;
    const unsigned keys = r() % 4;
    for (unsigned k = 0; k < keys; ++k) {
        std::string name = std::string(OptionPrefixText()) + kNames[r() % 5];
        GZServiceString key(name.c_str());
        gz::AnyUint32 any(r() % 3);
        set.cGZPropertySetString::SetProperty(&key, &any);
    }
    if (r() % 3) {
        GZServiceString key(Cells::kCellNames[2]);
        gz::AnyBoolean any(uint8_t(r() % 2));
        set.cGZPropertySetString::SetProperty(&key, &any);
    }
    if (r() % 4 == 0) return;
    const unsigned count = 1 + r() % (devices + 1);
    {
        GZServiceString key(Cells::kCellNames[0]);
        gz::AnySint32 any(int32_t(r() % count));
        set.cGZPropertySetString::SetProperty(&key, &any);
    }
    std::string text = std::to_string(count) + ";";
    for (unsigned i = 0; i < count; ++i) {
        const char *const numbers[] = {"0", "1", "\x01", "\x02", ""};
        text += numbers[r() % 5];
        text += ";";
        const std::string card = kCards[r() % 5];
        text += card.substr(0, card.find(';'));
        text += ";a;b;c;d;";
    }
    GZServiceString key(Cells::kCellNames[1]);
    gz::AnyString any(text.c_str());
    set.cGZPropertySetString::SetProperty(&key, &any);
}

Blob RunDetectAll(difftest::Context &ctx, uint32_t seed)
{
    Build(ctx, seed);
    Mgr *m = M();
    std::mt19937 r(seed ^ 0xde7ec7u);
    F(kFramework).Set(5, "ddp", 0, DetectFrameworkQuery);
    F(kFramework).value[0] = 1; // without a settings set the original's RestoreActiveDevice reads through null
    const unsigned devices = r() % (kMaxDevices + 1);
    F(kEnumFake).Set(23, 0, devices);
    F(kEnumFake).Set(24, "d", 0, EnumDeviceAt);
    F(kEnumFake).refs = 0;
    for (unsigned i = 0; i < kMaxDevices; ++i) {
        gInfoSets[i] = new cGZPropertySetString;
        gInfoSets[i]->mRefCount = 1;
        Prefill(r, *gInfoSets[i]);
        F(kDevFake + i).Set(16, 0, &F(kDevInfoFake + i));
        F(kDevFake + i).Set(25, 0);
        F(kDevInfoFake + i).Set(22, 0, gInfoSets[i]);
    }
    FillNextSettings(r, devices);
    m->mActiveDevice = int32_t(r() % (kMaxDevices + 1)) - 1; // RestoreActiveDevice sets it anyway
    gFakeRng.seed(seed * 31 + 1);

    Blob b;
    difftest::FreeRecorder frees;
    Call<void(__thiscall *)(void *)>(ctx, 0xcd4270, 0, kDropped);
    frees.Stop();
    for (Device *d : gDevices) b.push_back(frees.Freed(d));
    DumpManager(b, m);
    for (const Device *d : m->mDevices) {
        DumpRecord(b, d);
        b.push_back(d->mIndex);
        b.push_back(svcfx::Norm(shape::P(d->mDevice)));
        b.push_back(d->mFlags);
        b.push_back(uint32_t(d->mNumbers.size()));
    }
    b.push_back(uint32_t(m->mActiveDevice));
    b.push_back(m->mActiveSoftware);
    for (const cGZPropertySetString *set : gInfoSets) DumpSet(b, set);
    DumpSet(b, gSettings);
    DumpSet(b, gNextSettings);
    svcfx::CaptureFakes(b, kValueKinds);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    b.push_back(gTrapHits);

    // Teardown (not compared): the new records (Shutdown deleted the old), the manager, the sets.
    for (Device *d : m->mDevices) delete d;
    m->mDevices.clear();
    m->mSettings.mObject = nullptr;
    m->mListener.mObject = nullptr;
    ctx.Original<void(__thiscall *)(void *)>(0xccea70)(gBox.bytes);
    delete gSettings;
    delete gNextSettings;
    for (cGZPropertySetString *&set : gInfoSets) {
        delete set;
        set = nullptr;
    }
    return b;
}

} // namespace

DIFF_TEST(ConfigManager_DetectAndConfigure, 0xcd4270)
{
    HeapAllocatorScope allocator(ctx);
    svcfx::Globals globals;
    globals.Set(kFrameworkCell, &F(kFramework));
    Cells cells;
    const shape::StandIn detect(0xcd0600, &Device::DetectProcessor, &FakeDetect);
    const EntryRedirect script(0xcd3550, reinterpret_cast<const void *>(&FakeScript));
    const EntryRedirect log(0xcd2190, reinterpret_cast<const void *>(&FakeLog));
    const EntryRedirect ourScript(MemberAddress<&Mgr::RunConfigurationScript>(), reinterpret_cast<const void *>(&FakeScript));
    const EntryRedirect ourLog(MemberAddress<&Mgr::WriteConfigLog>(), reinterpret_cast<const void *>(&FakeLog));
    for (uint32_t seed = 0; seed < 400; ++seed) {
        gRoute = 0;
        gTrapHits = 0;
        const Blob original = RunDetectAll(ctx, seed);
        for (int route = 1; route <= 2; ++route) {
            gRoute = route;
            gTrapHits = 0;
            const Blob ours = RunDetectAll(ctx, seed);
            Compare(ctx, "slot5", seed, original, ours);
            ++ctx.cases;
        }
    }
    gRoute = 0;
    allocator.Check("slot5");
}

// ======================================================================================================================
// The configuration script's commands and functions (src/ts/cTSConfigurationManagerCommands.cpp): the registration
// functions 0xcd40a0 / 0xcb9200 build the objects on each side, a fake parser (a raw object: the primary table of 51
// slots, the vbptr and the cIGZUnknown face) captures what is registered and logs what the commands ask of it, and the
// objects are driven through their vtables on a device record the test owns. Only inputs the original survives are used
// (an original-side exception does not unwind through the harness).
// ======================================================================================================================
#include "game_allocator.h"
#include "gz/cArguments.h"
#include "gz/CommandParser.h"
#include "ts/cTSConfigurationManagerCommands.h"

namespace {

Blob gPLog;
std::vector<void *> gRegistered;

void PLogText(uint32_t tag, const char *text)
{
    gPLog.push_back(tag);
    PushText(gPLog, text ? text : "<null>");
}
void __fastcall PRegister(void *, void *, void *command)
{
    gPLog.push_back(0x4);
    gRegistered.push_back(command);
}
void __fastcall PRegisterMeta(void *, void *, void *command)
{
    gPLog.push_back(0x7);
    gRegistered.push_back(command);
}
void __fastcall POpenBlock(void *, void *, void *block)
{
    uint32_t index = 0xffff;
    for (uint32_t i = 0; i < gRegistered.size(); ++i)
        if (gRegistered[i] == block) index = i;
    gPLog.push_back(0x10);
    gPLog.push_back(index);
}
void __fastcall PRunExpanded(void *, void *, const char *name, const char *text)
{
    PLogText(0x13, name);
    PLogText(0x14, text);
}
uint8_t __fastcall PEvalBool(void *, void *, const char *text)
{
    PLogText(0x1e, text);
    return std::strtod(text, nullptr) != 0.0;
}
float __fastcall PEvalFloat(void *, void *, const char *text)
{
    PLogText(0x1f, text);
    return float(std::strtod(text, nullptr));
}
int32_t __fastcall PEvalInt(void *, void *, const char *text)
{
    PLogText(0x20, text);
    return int32_t(std::strtol(text, nullptr, 0));
}
uint32_t __fastcall PEvalUint(void *, void *, const char *text)
{
    PLogText(0x21, text);
    return uint32_t(std::strtoul(text, nullptr, 0));
}
uint8_t __fastcall PIsCaseSensitive(void *, void *) { return 1; }
void __fastcall PTrap(void *, void *) { gPLog.push_back(0xbad); }
uint32_t __fastcall UQuery(void *, void *, uint32_t, void **) { gPLog.push_back(0x2e0); return 0; }
uint32_t __fastcall UAddRef(void *, void *) { gPLog.push_back(0x2e1); return 1; }
uint32_t __fastcall URelease(void *, void *)
{
    gPLog.push_back(0x2e2);
    return 0;
}

struct RawParser {
    void **vt;          // +0 the primary table
    const int32_t *vb;  // +4 the virtual base table
    void **unknownVt;   // +8 the cIGZUnknown face
};
void *gParserVt[51];
void *gUnknownVt[3];
int32_t gParserVb[2] = {-4, 4}; // the virtual base (cIGZUnknown) is at +8: the table is read from +4
RawParser gParser;

RawParser *ParserObject()
{
    for (void *&slot : gParserVt) slot = reinterpret_cast<void *>(&PTrap);
    gParserVt[4] = reinterpret_cast<void *>(&PRegister);
    gParserVt[7] = reinterpret_cast<void *>(&PRegisterMeta);
    gParserVt[16] = reinterpret_cast<void *>(&POpenBlock);
    gParserVt[19] = reinterpret_cast<void *>(&PRunExpanded);
    gParserVt[30] = reinterpret_cast<void *>(&PEvalBool);
    gParserVt[31] = reinterpret_cast<void *>(&PEvalFloat);
    gParserVt[32] = reinterpret_cast<void *>(&PEvalInt);
    gParserVt[33] = reinterpret_cast<void *>(&PEvalUint);
    gParserVt[43] = reinterpret_cast<void *>(&PIsCaseSensitive);
    gUnknownVt[0] = reinterpret_cast<void *>(&UQuery);
    gUnknownVt[1] = reinterpret_cast<void *>(&UAddRef);
    gUnknownVt[2] = reinterpret_cast<void *>(&URelease);
    gParser = {gParserVt, gParserVb, gUnknownVt};
    return &gParser;
}

void *const *VtOf(void *object) { return *static_cast<void *const *const *>(object); }
template <class R = void, class... A> R CallSlot(void *object, unsigned slot, A... args)
{
    return reinterpret_cast<R(__thiscall *)(void *, A...)>(VtOf(object)[slot])(object, args...);
}

// ---- a device and its enumeration for the capability queries ----

struct RawObject {
    void **vt;
};
void *gEnumVt[24];
void *gDeviceVt[24];
void *gSystemVt[28];
RawObject gEnum{gEnumVt};
RawObject gDeviceObject{gDeviceVt};
RawObject gSystem{gSystemVt};
void *__fastcall DGetEnum(void *, void *) { return &gEnum; }
uint8_t __fastcall EHasCap(void *, void *, uint32_t index)
{
    gPLog.push_back(0xe20);
    gPLog.push_back(index);
    return index % 3 == 1;
}
uint32_t __fastcall EGetLimit(void *, void *, uint32_t index)
{
    gPLog.push_back(0xe21);
    gPLog.push_back(index);
    return index * 100 + 7;
}
int32_t __fastcall SCurrent(void *, void *) { return 0; }
void *__fastcall SDevice(void *, void *, uint32_t) { return &gDeviceObject; }
void SetUpDevice()
{
    gDeviceVt[16] = reinterpret_cast<void *>(&DGetEnum);
    gEnumVt[20] = reinterpret_cast<void *>(&EHasCap);
    gEnumVt[21] = reinterpret_cast<void *>(&EGetLimit);
    gSystemVt[21] = reinterpret_cast<void *>(&SCurrent);
    gSystemVt[24] = reinterpret_cast<void *>(&SDevice);
}

// The two capability name tables (cells 0x1107668 / 0x1107674: not initialised in the harness) filled for the test.
struct CapTables {
    static constexpr uint32_t kCells[2] = {0x1107668, 0x1107674};
    uint8_t saved[2][sizeof(nGZCommandParser::EnumTable)];
    CapTables()
    {
        for (unsigned i = 0; i < 2; ++i) {
            std::memcpy(saved[i], GameAddress<void>(kCells[i]), sizeof(saved[i]));
            auto *table = ::new (GameAddress<void>(kCells[i])) nGZCommandParser::EnumTable;
            table->entries.push_back({"beta", 4});
            table->entries.push_back({"alpha", 1 + int32_t(i)});
            table->entries.push_back({"gamma", 9 + int32_t(i)});
        }
    }
    ~CapTables()
    {
        for (unsigned i = 0; i < 2; ++i) {
            GameAddress<nGZCommandParser::EnumTable>(kCells[i])->~EnumTable();
            std::memcpy(GameAddress<void>(kCells[i]), saved[i], sizeof(saved[i]));
        }
    }
};

void DumpValues(Blob &b, const Device *d)
{
    b.push_back(0xa1);
    for (const Option &o : d->mOptions) {
        PushText(b, o.mName.c_str());
        for (const Value &v : o.mValues) {
            b.push_back(0xa2);
            for (const auto *list : {&v.mBooleans, &v.mUint32s, &v.mSint32s, &v.mFloats}) {
                b.push_back(uint32_t(list->size()));
                for (const Setting &s : *list) {
                    PushText(b, s.mName.c_str());
                    // A flag is one byte; the original leaves the rest of its word as it was on the stack.
                    b.push_back(list == &v.mBooleans ? s.mValue & 0xff : s.mValue);
                }
            }
        }
    }
    for (const std::string &line : d->mText) PushText(b, line.c_str());
}

nGZCommandParser::cArguments *Args(const char *text)
{
    auto *args = new nGZCommandParser::cArguments;
    args->Parse((std::string("cmd ") + text).c_str(), 1, 1); // the first word is the command's name
    return args;
}
void Execute(void *command, const char *text)
{
    nGZCommandParser::cArguments *args = Args(text);
    CallSlot<void>(command, 4, static_cast<nGZCommandParser::cIArguments *>(args));
    delete args;
}
gzexpr::Value Evaluate(void *face, const char *text)
{
    void *function = CallSlot<void *>(face, 4);
    const char *cursor = text;
    return reinterpret_cast<gzexpr::Value(__thiscall *)(void *, const char **, void *)>(VtOf(function)[0])(function, &cursor, nullptr);
}
void PushValue(Blob &b, const gzexpr::Value &v)
{
    for (float f : v.v) b.push_back(std::bit_cast<uint32_t>(f));
    b.push_back(uint32_t(v.type));
}

constexpr const char *kPropertyNames[] = {"one", "two", "three"};
constexpr const char *kPropertyNumbers[] = {"0", "7", "-3", "2.5", "1e3", "4000000000", "12", "1e30", "-1e30", "9.3e18", "-4e9"};

Blob RunCommands(difftest::Context &ctx, uint32_t seed, bool original)
{
    std::mt19937 r(seed * 977 + 5);
    gPLog.clear();
    gRegistered.clear();
    RawParser *parser = ParserObject();
    Device *device = new Device;
    device->mOptionIndex = -1;
    device->mIndex = 0;
    device->mErrorCode = 0; // the record is dumped: the constructor leaves these as the block came
    device->mCardFound = 0;
    device->mDevice = nullptr;
    device->mValueIndex = -1;
    device->mVendorId = 0x10de + (r() % 2);
    device->mDeviceId = 0x20 + (r() % 3);
    device->mText88 = r() % 4 ? "6.1.2.4520" : "7.0.0.1";
    Blob b;
    if (original) {
        ctx.Original<void(__cdecl *)(void *)>(0xcd40a0)(parser);
        ctx.Original<void(__cdecl *)(void *, void *)>(0xcb9200)(parser, &gDeviceObject);
    } else {
        tsconfig::RegisterConfigurationCommands(reinterpret_cast<nGZCommandParser::cIBaseParser *>(parser));
        tsconfig::RegisterDeviceCapFunctions(reinterpret_cast<nGZCommandParser::cIBaseParser *>(parser),
                                             reinterpret_cast<nGZGraphic4::cIDeviceDX *>(&gDeviceObject));
    }
    // The registration order: option, vendor, compareDriverBuild, logSystemInfo, setOption, getOption, the two caps.
    void *const option = gRegistered[0], *const vendor = gRegistered[1], *const compare = gRegistered[2];
    void *const logInfo = gRegistered[3], *const setOption = gRegistered[4], *const getOption = gRegistered[5];
    void *const capInt = gRegistered[6], *const capBool = gRegistered[7];
    b.push_back(uint32_t(gRegistered.size()));
    for (void *command : {option, vendor, logInfo, setOption}) {
        CallSlot<void>(command, 3, static_cast<void *>(parser), static_cast<void *>(device));
        PushText(b, CallSlot<const char *>(command, 5));
    }
    for (void *function : {compare, getOption, capInt, capBool}) {
        CallSlot<void>(function, 3, static_cast<void *>(parser), static_cast<void *>(device));
        PushText(b, CallSlot<const char *>(function, 5));
    }
    b.push_back(*CallSlot<const char *>(compare, 6, 0u) != 0); // the help is ours (DEVIATION(prose)): that there is one

    // Option blocks with properties.
    const unsigned blocks = 1 + r() % 3;
    for (unsigned k = 0; k < blocks; ++k) {
        const char *name = k == 1 ? "Shadows" : kNames[r() % 3];
        Execute(option, name);
        b.push_back(uint32_t(device->mValueIndex)); // a new block starts without a value selected
        for (const char *child : {"setting", "boolProp", "intProp", "sintProp", "uintProp", "floatProp"}) {
            void *c = CallSlot<void *>(option, 11, child, uint32_t(std::strlen(child)));
            b.push_back(c != nullptr);
            if (c) {
                CallSlot<void>(c, 3, static_cast<void *>(parser), static_cast<void *>(device));
                PushText(b, CallSlot<const char *>(c, 5));
            }
        }
        const unsigned values = 1 + r() % 3;
        for (unsigned v = 0; v < values; ++v) {
            const std::string setting = std::to_string(r() % 4);
            void *s = CallSlot<void *>(option, 11, "setting", 7u);
            Execute(s, setting.c_str());
            const unsigned lines = r() % 5;
            for (unsigned l = 0; l < lines; ++l) {
                static const char *const kinds[] = {"boolProp", "intProp", "sintProp", "uintProp", "floatProp"};
                const char *kind = kinds[r() % 5];
                void *c = CallSlot<void *>(option, 11, kind, uint32_t(std::strlen(kind)));
                const std::string line = std::string(kPropertyNames[r() % 3]) + " " + kPropertyNumbers[r() % 7];
                Execute(c, line.c_str());
            }
        }
        CallSlot<void>(option, 9);
        b.push_back(uint32_t(device->mOptionIndex));
    }
    DumpValues(b, device);

    // Vendor blocks and cards.
    const unsigned vendors = r() % 4;
    for (unsigned k = 0; k < vendors; ++k) {
        const std::string line = std::string("Vendor") + char('A' + k) + " 0x10de 0x1002";
        Execute(vendor, line.c_str());
        void *card = CallSlot<void *>(vendor, 11, "card", 4u);
        b.push_back(card != nullptr);
        if (card) {
            CallSlot<void>(card, 3, static_cast<void *>(parser), static_cast<void *>(device));
            PushText(b, CallSlot<const char *>(card, 5));
            for (unsigned c = 0; c < 2; ++c) {
                const std::string text = "0x" + std::to_string(20 + 10 * (r() % 4)) + " CardName" + std::to_string(c);
                Execute(card, text.c_str());
            }
        }
        CallSlot<void>(vendor, 9);
    }
    Execute(logInfo, "\"a log line\"");
    Execute(logInfo, "another");
    // setOption and getOption on options the blocks made.
    for (const Option &o : device->mOptions) {
        const std::string text = o.mName + " " + std::to_string(r() % 3);
        Execute(setOption, text.c_str());
        const std::string call = "(" + o.mName + ")";
        PushValue(b, Evaluate(getOption, call.c_str()));
    }
    PushValue(b, Evaluate(getOption, "(NoSuchOption)"));
    if (!original) { // checks of ours alone leave no trace in the compared record
        const size_t mark = gPLog.size();
        bool unknownThrown = false;
        try {
            Execute(setOption, "NoSuchOption 1");
        } catch (const nGZCommandParser::cError &) {
            unknownThrown = true;
        }
        if (!unknownThrown) ctx.Fail("commands: setOption on an unknown option did not throw");
        // The name stops at the first character that is not a letter or a digit and the closing bracket must follow,
        // so a dotted build never parses: the call always throws (the original's throw cannot unwind here).
        for (const char *text : {"(6.1.2.4520)", "(6)", "(x)", "()"}) {
            bool thrown = false;
            try {
                Evaluate(compare, text);
            } catch (const nGZCommandParser::cError &) {
                thrown = true;
            }
            if (!thrown) ctx.Fail("commands: compareDriverBuild(%s) did not throw", text);
        }
        gPLog.resize(mark);
    }
    PushValue(b, Evaluate(capInt, "(alpha)"));
    PushValue(b, Evaluate(capInt, "(gamma)"));
    PushValue(b, Evaluate(capBool, "(beta)"));
    PushValue(b, Evaluate(capBool, "(alpha)"));
    // A query without a device asks the current one.
    void *const savedCache = *GameAddress<void *>(0x10ca87c);
    *GameAddress<void *>(0x10ca87c) = &gSystem;
    {
        void *nullInt = nullptr, *nullBool = nullptr;
        if (original) {
            const size_t before = gRegistered.size();
            ctx.Original<void(__cdecl *)(void *, void *)>(0xcb9200)(parser, nullptr);
            nullInt = gRegistered[before];
            nullBool = gRegistered[before + 1];
        } else {
            const size_t before = gRegistered.size();
            tsconfig::RegisterDeviceCapFunctions(reinterpret_cast<nGZCommandParser::cIBaseParser *>(parser), nullptr);
            nullInt = gRegistered[before];
            nullBool = gRegistered[before + 1];
        }
        PushValue(b, Evaluate(nullInt, "(beta)"));
        PushValue(b, Evaluate(nullBool, "(gamma)"));
    }
    *GameAddress<void *>(0x10ca87c) = savedCache;

    DumpRecord(b, device);
    b.push_back(uint32_t(device->mText.size())); // what logSystemInfo collected
    for (const std::string &line : device->mText) PushText(b, line.c_str());
    b.insert(b.end(), gPLog.begin(), gPLog.end());
    for (void *object : gRegistered)
        if (object) CallSlot<uint32_t>(object, 2);
    delete device;
    return b;
}

} // namespace

// The command and function classes ConfigScript_Commands drives through the registered factories, by the RVA of each
// virtual it exercises (Evaluate/Execute/SetContext/Release and friends):
//   device-cap functions   0xcb9040 (boolean)  0xcb90f0 (integer)
//   compareDriverBuild     0xccec30  0xccf9e0      getOption  0xcceda0
//   card 0xccfa20 0xcd32a0   logSystemInfo 0xccfab0   optionBlock 0xccfba0 0xcd3320 0xcd3330
//   float property 0xccfdc0   setting 0xccfee0 0xcd32f0   sint property 0xccffb0   uint property 0xcd00f0
//   setOption 0xcd0230   vendor 0xcd0290 0xcd3310 0xcd34d0

DIFF_TEST(ConfigScript_Commands, 0xcd40a0)
{
    difftest_alloc::GameAllocatorFixture generalAllocator;
    HeapAllocatorScope allocator(ctx);
    Cells cells;
    CapTables tables;
    SetUpDevice();
    svcfx::Globals globals;
    for (uint32_t seed = 0; seed < 120; ++seed) {
        const Blob original = RunCommands(ctx, seed, true);
        const Blob ours = RunCommands(ctx, seed, false);
        Compare(ctx, "commands", seed, original, ours);
        ++ctx.cases;
    }
    allocator.Check("commands");
}

// ======================================================================================================================
// GetUploadTarget (0xcd0d80) and its string splitter (0xaf6c00): the command line's switches, the testing cheats' flag and
// the log path decide whether and where the config log is uploaded. The framework, its command line, the cheats service and
// its property set are recording fakes.
// ======================================================================================================================
#include <map>

namespace {

constexpr unsigned kCmdLineFake = 1, kCheatsFake = 2, kCheatPropsFake = 3;
enum : uint32_t { evSwitch = 0xe0, evHas = 0xe1, evGet = 0xe2 };

std::map<std::string, std::string> gSwitches; // the command line's switches and their values
bool gCheatsPresent = true, gCheatsKnown = true;
uint8_t gCheatsValue = 1;

// The command line's slot 8 (switch, value out, trim quotes) and slot 9 (switch): the high bits of the result are
// garbage the callers ignore.
uint32_t CmdSwitchValue(svcfx::Obj *, uint32_t *args)
{
    cIGZString *const key = reinterpret_cast<cIGZString *>(uintptr_t(args[0]));
    svcfx::Ev(evSwitch);
    PushText(svcfx::gEv, key->ToChar());
    svcfx::Ev(args[2] & 0xff);
    const auto at = gSwitches.find(key->ToChar());
    if (at == gSwitches.end()) return 0x5500;
    reinterpret_cast<cIGZString *>(uintptr_t(args[1]))->FromChar(at->second.c_str());
    return 0x5501;
}
uint32_t CmdSwitchPresent(svcfx::Obj *, uint32_t *args)
{
    cIGZString *const key = reinterpret_cast<cIGZString *>(uintptr_t(args[0]));
    svcfx::Ev(evSwitch);
    PushText(svcfx::gEv, key->ToChar());
    return 0x7700 | uint32_t(gSwitches.count(key->ToChar()));
}
// The framework's slot 5 (service id, interface id, out) hands out the cheats service, the command line is slot 21.
uint32_t UploadFrameworkQuery(svcfx::Obj *, uint32_t *args)
{
    svcfx::Ev(args[0]);
    svcfx::Ev(args[1]);
    void **const out = static_cast<void **>(reinterpret_cast<void *>(uintptr_t(args[2])));
    if (!gCheatsPresent) return 0;
    *out = &F(kCheatsFake);
    ++F(kCheatsFake).refs;
    return 1;
}
uint32_t CheatsHas(svcfx::Obj *, uint32_t *args)
{
    svcfx::Ev(evHas);
    PushText(svcfx::gEv, reinterpret_cast<const GZServiceString *>(uintptr_t(args[0]))->c_str());
    return gCheatsKnown;
}
uint32_t CheatsGet(svcfx::Obj *, uint32_t *args)
{
    svcfx::Ev(evGet);
    PushText(svcfx::gEv, reinterpret_cast<const GZServiceString *>(uintptr_t(args[0]))->c_str());
    reinterpret_cast<uint8_t *>(uintptr_t(args[1]))[4] = gCheatsValue;
    return 0;
}

void BuildUploadFakes()
{
    svcfx::ResetAll();
    svcfx::gFrameworkIndex = kFramework;
    F(kFramework).Set(5, "ddp", 0, UploadFrameworkQuery);
    F(kFramework).Set(21, 0, &F(kCmdLineFake));
    F(kCmdLineFake).Set(8, "xxd", 0, CmdSwitchValue);
    F(kCmdLineFake).Set(9, "x", 0, CmdSwitchPresent);
    F(kCheatsFake).Set(3, 0, &F(kCheatPropsFake));
    F(kCheatPropsFake).Set(10, "x", 0, CheatsHas);
    F(kCheatPropsFake).Set(9, "xx", 0, CheatsGet);
}

const char *const kUploadValues[] = {"on", "ON", "On", "off", "no", "", "x"};
const char *const kLogValues[] = {"on", "ON", "off", "OFF", "", "host", "host/dir", "/dir", "host/", "a/b/c", "Host/Dir/", "on/x", "h;d"};
const char *const kPathTexts[] = {"", "C:\\logs\\machine-config-log.txt", "p"};

Blob RunUploadTarget(difftest::Context &ctx, uint32_t seed, bool original)
{
    std::mt19937 r(seed * 2654435761u + 11);
    BuildUploadFakes();
    gSwitches.clear();
    if (r() % 3) gSwitches["uploadLog"] = kUploadValues[r() % 7];
    if (r() % 3) gSwitches["configLog"] = kLogValues[r() % 13];
    gCheatsPresent = r() % 4 != 0;
    gCheatsKnown = r() % 3 != 0;
    gCheatsValue = uint8_t(r() % 4);

    alignas(8) uint8_t buffer[sizeof(Mgr)];
    Mgr *const m = ::new (buffer) Mgr;
    m->mLogPath.mString.FromChar(kPathTexts[r() % 3]);
    cRZString server("S0"), directory("D0"), path("P0");
    server.FromChar(r() % 2 ? "old server text that is long" : "s");
    Blob b;
    uint32_t result;
    difftest::FreeRecorder frees;
    if (original)
        result = ctx.Original<uint8_t(__thiscall *)(void *, void *, void *, void *)>(0xcd0d80)(m, &server, &directory, &path) & 0xff;
    else
        result = m->GetUploadTarget(&server, &directory, &path);
    frees.Stop();
    b.push_back(result & 0xff);
    PushText(b, server.ToChar());
    PushText(b, directory.ToChar());
    PushText(b, path.ToChar());
    PushText(b, m->mLogPath.mString.ToChar());    svcfx::CaptureFakes(b, kValueKinds);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    m->~Mgr();
    return b;
}

Blob RunSplit(difftest::Context &ctx, uint32_t seed, bool original)
{
    std::mt19937 r(seed + 5);
    static const char *const texts[] = {"", "abc", "a;b", ";b", "a;", ";", "a;b;c", "host;dir/;x", "a,b;c", "h/d/e"};
    static const char *const delimiters[] = {";", ",;/", "", "xyz"};
    cRZString text(texts[r() % 10]);
    const char *const delimiter = r() % 6 == 0 ? nullptr : delimiters[r() % 4];
    alignas(8) uint8_t headBytes[sizeof(cRZString)];
    cRZString *head = reinterpret_cast<cRZString *>(headBytes);
    cRZString *returned;
    if (original)
        returned = ctx.Original<cRZString *(__cdecl *)(void *, void *, const char *)>(0xaf6c00)(headBytes, &text, delimiter);
    else
        returned = tsconfig::SplitOffHead(head, &text, delimiter);
    Blob b;
    b.push_back(returned == head);
    PushText(b, head->ToChar());
    PushText(b, text.ToChar());
    head->~cRZString();
    return b;
}

} // namespace

DIFF_TEST(ConfigManager_UploadTarget, 0xcd0d80)
{
    HeapAllocatorScope allocator(ctx);
    difftest_alloc::GameAllocatorFixture generalAllocator;
    svcfx::Globals globals;
    globals.Set(kFrameworkCell, &F(kFramework));
    for (uint32_t seed = 0; seed < 600; ++seed) {
        const Blob original = RunUploadTarget(ctx, seed, true);
        const Blob ours = RunUploadTarget(ctx, seed, false);
        Compare(ctx, "upload", seed, original, ours);
        ++ctx.cases;
    }
    allocator.Check("upload");
}

DIFF_TEST(ConfigManager_SplitOffHead, 0xaf6c00)
{
    HeapAllocatorScope allocator(ctx);
    difftest_alloc::GameAllocatorFixture generalAllocator;
    for (uint32_t seed = 0; seed < 400; ++seed) {
        const Blob original = RunSplit(ctx, seed, true);
        const Blob ours = RunSplit(ctx, seed, false);
        Compare(ctx, "split", seed, original, ours);
        ++ctx.cases;
    }
    allocator.Check("split");
}

// ======================================================================================================================
// The device record's option accessors the setOption / getOption commands use (0xcd54b0, 0xcd1980), and the cached
// file-system face (0x9c59d9) with the acquire it uses (0x20dafa).
// ======================================================================================================================
#include "app/FileSystemService.h"
#include "rz/Singleton_20ddfb.h"

namespace {

Blob RunOptionAccessors(difftest::Context &ctx, uint32_t seed, bool original)
{
    std::mt19937 r(seed * 977u + 3);
    gHasEmpty = false;
    Device *d = MakeDevice(r, 0, true);
    Blob b;
    static const char *const queries[] = {"Shadows", "Light", "TextureQualityLevel", "", "Fog", "Empty", "Nope", "shadows", "Shad", "ShadowsX"};
    for (unsigned k = 0; k < 6; ++k) {
        const char *const name = queries[r() % 10];
        const uint32_t value = r() % 4 ? r() % 5 : r();
        if (original) {
            b.push_back(ctx.Original<uint8_t(__thiscall *)(Device *, const char *, uint32_t)>(0xcd54b0)(d, name, value) & 0xff);
            b.push_back(ctx.Original<uint32_t(__thiscall *)(const Device *, const char *)>(0xcd1980)(d, name));
        } else {
            b.push_back(d->SetOption(name, value));
            b.push_back(d->GetOption(name));
        }
        DumpDevice(b, d);
    }
    delete d;
    return b;
}

// A fake file-system service behind the framework's slot 5.
constexpr unsigned kFileServiceFake = 1;
uint32_t FileFrameworkQuery(svcfx::Obj *self, uint32_t *args)
{
    svcfx::Ev(args[0]);
    svcfx::Ev(args[1]);
    if (!self->value[0]) return 0;
    *static_cast<void **>(reinterpret_cast<void *>(uintptr_t(args[2]))) = &F(kFileServiceFake);
    ++F(kFileServiceFake).refs;
    return 1;
}

Blob RunFileSystem(difftest::Context &ctx, uint32_t seed, bool original)
{
    svcfx::ResetAll();
    svcfx::gFrameworkIndex = kFramework;
    F(kFramework).Set(5, "ddp", 0, FileFrameworkQuery);
    F(kFramework).value[0] = seed % 3 != 0;
    F(kFileServiceFake).refs = 5;
    Blob b;
    const uint32_t cached = seed % 4 == 0 ? 0u : svcfx::P(&F(kFileServiceFake));
    *GameAddress<uint32_t>(0x10f51c4) = cached;
    *GameAddress<uint32_t>(kFrameworkCell) = seed % 7 == 0 ? 0u : svcfx::P(&F(kFramework));
    void *answer;
    if (seed % 2) {
        answer = original ? ctx.Original<void *(__cdecl *)()>(0x9c59d9)() : static_cast<void *>(CachedFileSystem());
        b.push_back(svcfx::Norm(svcfx::P(answer)));
    } else {
        void *slot = reinterpret_cast<void *>(0x5e5e5e5e);
        if (original) ctx.Original<void *(__thiscall *)(void *)>(0x20dafa)(&slot);
        else reinterpret_cast<ScopedRef *>(&slot)->AcquireFileSystemRef();
        b.push_back(svcfx::NormOut(svcfx::P(slot)));
    }
    b.push_back(*GameAddress<uint32_t>(0x10f51c4) == cached ? 0 : svcfx::Norm(*GameAddress<uint32_t>(0x10f51c4)));
    svcfx::CaptureFakes(b, kValueKinds);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    return b;
}

} // namespace

DIFF_TEST(ConfigManager_OptionAccessors, 0xcd54b0)
{
    HeapAllocatorScope allocator(ctx);
    for (uint32_t seed = 0; seed < 300; ++seed) {
        const Blob original = RunOptionAccessors(ctx, seed, true);
        const Blob ours = RunOptionAccessors(ctx, seed, false);
        Compare(ctx, "options", seed, original, ours);
        ++ctx.cases;
    }
    allocator.Check("options");
}

DIFF_TEST(ConfigManager_FileSystem, 0x9c59d9)
{
    svcfx::Globals globals;
    globals.SetWord(0x10f51c4, 0);
    globals.SetWord(kFrameworkCell, 0);
    for (uint32_t seed = 0; seed < 60; ++seed) {
        const Blob original = RunFileSystem(ctx, seed, true);
        const Blob ours = RunFileSystem(ctx, seed, false);
        Compare(ctx, "filesystem", seed, original, ours);
        ++ctx.cases;
    }
}

// ======================================================================================================================
// The configuration script's run (0xcd3550) and the name lookup (0xccf9f0). The script's collaborators are stood in on
// both sides: the COM registry (0x1ae18d) hands out a fake class factory whose slot 3 returns the fake parser, the
// candidate list (0x1d0c60) and PathExists (0x1c1242) are drawn, the command line is the upload test's fake. The parser
// logs everything it is asked; the commands it is handed are released afterwards. The not-found path throws a parser
// error on our side only: an original-side exception does not unwind through the harness.
// ======================================================================================================================
#include "app/AppInit.h"
#include "rz/StaticGetters.h"
#include "rz/cRZFile.h"
#include <list>

namespace {

struct RawCom {
    void **vt;
};
void *gComVt[8];
RawCom gCom{gComVt};
std::vector<std::string> gCandidates;
uint32_t gExistsMask = 0, gExistsCalls = 0;

uint32_t __fastcall ComGetClassObject(void *, void *, uint32_t clsid, uint32_t iid, void **out)
{
    gPLog.push_back(0x300);
    gPLog.push_back(clsid);
    gPLog.push_back(iid);
    *out = &gParser;
    return 1;
}
cIGZCOM *__cdecl StandGZCOM()
{
    gPLog.push_back(0x301);
    return reinterpret_cast<cIGZCOM *>(&gCom);
}
uint32_t __cdecl StandOptionList(uint32_t option, uint32_t list, uint32_t a, uint32_t b, uint32_t mask)
{
    gPLog.push_back(0x302);
    gPLog.push_back(option);
    gPLog.push_back(a);
    gPLog.push_back(b);
    gPLog.push_back(mask);
    auto *const paths = reinterpret_cast<std::list<GZString, GZServiceAllocator<GZString>> *>(uintptr_t(list));
    for (const std::string &text : gCandidates) paths->push_back(GZString(text.c_str()));
    return 1;
}
bool __cdecl StandPathExists(const cIGZString &path)
{
    gPLog.push_back(0x303);
    PushText(gPLog, reinterpret_cast<const cRZString &>(path).mString.c_str());
    return (gExistsMask >> (gExistsCalls++ & 31) & 1) != 0;
}
void __fastcall PInitialise(void *, void *, uint32_t caseSensitive) { gPLog.push_back(0x310), gPLog.push_back(caseSensitive & 0xff); }
void __fastcall PShutdown(void *) { gPLog.push_back(0x311); }
Device *gScriptDevice;
void __fastcall PSetContext(void *, void *, void *state)
{
    gPLog.push_back(0x312);
    gPLog.push_back(state == gScriptDevice);
}
void __fastcall PRunFile(void *, void *, const char *path, uint32_t flags)
{
    gPLog.push_back(0x313);
    PushText(gPLog, path);
    gPLog.push_back(flags);
}

Device *MakeScriptDevice(std::mt19937 &r)
{
    Device *d = new Device;
    static const char *const texts[] = {"", "GPU Vendor", "a machine string longer than the small buffer holds", "x", "1.2.3"};
    for (unsigned k = 0; k < 17; ++k) PushMachineString(d, texts[r() % 5]);
    for (unsigned k = 0; k < 16; ++k) {
        float v = float(int32_t(r() % 2000001) - 1000000) / float(1u << (r() % 12));
        if (r() % 9 == 0) v = r() % 2 ? 1e30f : 0.0f;
        d->mNumbers.push_back(v);
    }
    d->mFlags = r();
    d->mCardFound = r() % 2;
    d->mCardName = kCards[r() % 5];
    d->mCardVendor = texts[r() % 5];
    d->mIndex = r() % 4;
    d->mDevice = nullptr;
    d->mErrorCode = 0;
    d->mOptionIndex = d->mValueIndex = -1;
    d->mVendorId = d->mDeviceId = 0;
    return d;
}

Blob RunScriptCase(difftest::Context &ctx, uint32_t seed, bool original)
{
    std::mt19937 r(seed * 40503u + 17);
    BuildUploadFakes();
    gSwitches.clear();
    static const char *const configs[] = {"", "2", "off"};
    if (r() % 2) gSwitches["cardConfig"] = configs[r() % 3];
    if (r() % 3 == 0) gSwitches["softwareRendering"] = "";
    gPLog.clear();
    gRegistered.clear();
    ParserObject();
    gParserVt[0] = reinterpret_cast<void *>(&PInitialise);
    gParserVt[1] = reinterpret_cast<void *>(&PShutdown);
    gParserVt[3] = reinterpret_cast<void *>(&PSetContext);
    gParserVt[12] = reinterpret_cast<void *>(&PRunFile);
    for (void *&slot : gComVt) slot = nullptr;
    gComVt[3] = reinterpret_cast<void *>(&ComGetClassObject);
    gCandidates.clear();
    const unsigned count = 1 + r() % 3;
    for (unsigned i = 0; i < count; ++i) gCandidates.push_back(std::string("scripts/c") + std::to_string(r() % 50) + ".cfg");
    gExistsMask = r();
    gExistsCalls = 0;

    alignas(8) uint8_t buffer[sizeof(Mgr)];
    Mgr *const m = ::new (buffer) Mgr;
    m->mActiveDevice = int32_t(r() % 5) - 1;
    Device *const device = MakeScriptDevice(r);
    gScriptDevice = device;
    // Whatever the mask says, the list must contain a hit: make the last candidate exist.
    gExistsMask |= 1u << ((count - 1) & 31);
    if (original)
        ctx.Original<void(__thiscall *)(Mgr *, Device *)>(0xcd3550)(m, device);
    else
        m->RunConfigurationScript(device);
    Blob b = gPLog;
    b.push_back(uint32_t(gRegistered.size()));
    DumpRecord(b, device);
    svcfx::CaptureFakes(b, kValueKinds);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    for (void *object : gRegistered)
        if (object) CallSlot<uint32_t>(object, 2);
    gRegistered.clear();
    delete device;
    m->~Mgr();
    return b;
}

const tsconfig::NamedId kLookupTable[] = {{"alpha", 0}, {"beta", 1}, {"gamma", 5}, {"delta", -2}, {"dup", 1}, {}};
const tsconfig::NamedId kEmptyTable[] = {{}};

} // namespace

DIFF_TEST(ConfigScript_Run, 0xcd3550)
{
    HeapAllocatorScope allocator(ctx);
    difftest_alloc::GameAllocatorFixture generalAllocator;
    svcfx::Globals globals;
    globals.Set(kFrameworkCell, &F(kFramework));
    const shape::StandIn com(0x1ae18d, &GZCOM, &StandGZCOM);
    const shape::StandIn list(0x1d0c60, &appinit::GetAppOptionList, &StandOptionList);
    const shape::StandIn exists(0x1c1242, &cRZFile::PathExists, &StandPathExists);
    for (uint32_t seed = 0; seed < 300; ++seed) {
        const Blob original = RunScriptCase(ctx, seed, true);
        const Blob ours = RunScriptCase(ctx, seed, false);
        Compare(ctx, "script", seed, original, ours);
        ++ctx.cases;
    }
    allocator.Check("script");

    // No candidate names a file: ours throws the parser's error before it touches the parser (the original's throw
    // cannot be observed here).
    gPLog.clear();
    gCandidates.clear();
    gExistsMask = 0;
    BuildUploadFakes();
    alignas(8) uint8_t buffer[sizeof(Mgr)];
    Mgr *const m = ::new (buffer) Mgr;
    Device *const device = MakeScriptDevice(gFakeRng);
    bool thrown = false;
    try {
        m->RunConfigurationScript(device);
    } catch (const nGZCommandParser::cError &) {
        thrown = true;
    }
    if (!thrown) ctx.Fail("script: a missing script did not throw");
    if (gPLog.size() != 5 || gPLog[0] != 0x302) ctx.Fail("script: a missing script went on past the candidate list (%zu events)", gPLog.size());
    delete device;
    m->~Mgr();
}

DIFF_TEST(ConfigScript_NameOfId, 0xccf9f0)
{
    for (int32_t id = -4; id < 9; ++id) {
        for (const tsconfig::NamedId *table : {kLookupTable, kEmptyTable}) {
            const char *const a = ctx.Original<const char *(__cdecl *)(int32_t, const tsconfig::NamedId *)>(0xccf9f0)(id, table);
            const char *const b = tsconfig::NameOfId(id, table);
            if (a != b && std::strcmp(a, b) != 0) ctx.Fail("NameOfId(%d) orig %s ours %s", id, a, b);
            ++ctx.cases;
        }
    }
}

// ---- WriteConfigLog and its helpers (0xcd2190, 0xcd1c00, 0xcd1d80, 0xcd1f00) ----
//
// The log file is a fake: the text file's SetPath, Open, Close and WriteLine are stood in for on both sides (the original
// calls them through the vtable, ours directly; a StandIn patches the image's body and ours alike) and record what they get.
// The log directory, the file-system service and the date are stood in too; the "Log generated on" line is replaced by a
// fixed marker (the clock differs between the two calls).
#include "rz/cRZTextFile.h"
#include "app/ReportText.h"
#include <ctime>

namespace {

Blob gLog;
bool gOpenOk = true;
std::string gStamp; // the ", hh:mm" that ended the last "Log generated on" line

void __fastcall FakeSetPath(cRZFile *self, void *, const cIGZString &path)
{
    gLog.push_back(0x401);
    PushText(gLog, reinterpret_cast<const cRZString &>(path).mString.c_str());
}
bool __fastcall FakeOpen(cRZTextFile *self, void *, uint32_t access, uint32_t creation, uint32_t sharing)
{
    gLog.push_back(0x402);
    gLog.push_back(access);
    gLog.push_back(creation);
    gLog.push_back(sharing);
    self->mOpen = gOpenOk;
    return gOpenOk;
}
bool __fastcall FakeClose(cRZFile *self, void *)
{
    gLog.push_back(0x403);
    self->mOpen = false;
    return true;
}
bool __fastcall FakeWriteLine(cRZTextFile *self, void *, const char *text, uint32_t length)
{
    std::string masked;
    gLog.push_back(0x404);
    gLog.push_back(self->mOpen);
    gLog.push_back(length);
    if (std::strncmp(text, "Log generated on ", 17) == 0) { // the date is compared, the clock is masked: it is read per call
        const size_t full = std::strlen(text);
        gStamp = full > 5 ? text + full - 5 : "";
        masked.assign(text, full > 5 ? full - 5 : full);
        masked += "(hh:mm)";
        text = masked.c_str();
    }
    PushText(gLog, text);
    return true;
}
std::string gLogDirectory;
bool __cdecl FakeLogDirectory(uint32_t option, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    gLog.push_back(0x405);
    gLog.push_back(option);
    gLog.push_back(a);
    gLog.push_back(b);
    gLog.push_back(uint32_t(mask));
    out->FromChar(gLogDirectory.c_str());
    return true;
}
cIGZFileSystem *__cdecl FakeCachedFileSystem()
{
    gLog.push_back(0x406);
    return nullptr;
}

const char *const kLogTexts[] = {"", "cpu: 1 GHz", "100%% sure", "a line that is much longer than the small string buffer can hold, really"};

void FillMixedSet(std::mt19937 &r, cGZPropertySetString &set)
{
    const unsigned n = r() % 7;
    for (unsigned i = 0; i < n; ++i) {
        GZServiceString key(std::string("k") + std::to_string(i) + kSettingNames[r() % 5]);
        switch (r() % 6) {
        case 0: { gz::AnyBoolean any(uint8_t(r() % 3)); set.cGZPropertySetString::SetProperty(&key, &any); break; }
        case 1: { gz::AnySint32 any{int32_t(r())}; set.cGZPropertySetString::SetProperty(&key, &any); break; }
        case 2: { gz::AnyUint32 any(r()); set.cGZPropertySetString::SetProperty(&key, &any); break; }
        case 3: { gz::AnyFloat32 any(float(int32_t(r() % 20001) - 10000) / float(1 + r() % 64)); set.cGZPropertySetString::SetProperty(&key, &any); break; }
        case 4: { gz::AnyString any(kLogTexts[r() % 4]); set.cGZPropertySetString::SetProperty(&key, &any); break; }
        default: { gz::AnyUint32 any(r() % 9); set.cGZPropertySetString::SetProperty(&key, &any); break; }
        }
    }
}

Device *MakeLogDevice(std::mt19937 &r, uint32_t index)
{
    Device *d = new Device;
    d->mIndex = index;
    d->mErrorCode = 0;
    d->mCardFound = 0;
    d->mDevice = nullptr;
    d->mOptionIndex = d->mValueIndex = -1;
    d->mVendorId = d->mDeviceId = 0;
    static const char *const names[] = {"", "HOST", "a machine name longer than the small buffer holds", "x y"};
    for (unsigned k = 0; k < 17; ++k) PushMachineString(d, k == 4 ? names[r() % 4] : kLogTexts[r() % 4]);
    const unsigned lines = r() % 4;
    for (unsigned i = 0; i < lines; ++i) d->mText.push_back(kLogTexts[r() % 4]);
    const unsigned options = r() % 4;
    for (unsigned i = 0; i < options; ++i) {
        Option o;
        o.mName = kNames[r() % 5];
        o.mValues.resize(1 + r() % 3);
        for (Value &v : o.mValues) FillValue(r, v);
        o.mSaved = r();
        o.mCurrent = r();
        d->mOptions.push_back(std::move(o));
    }
    FillMixedSet(r, d->mApplied);
    FillMixedSet(r, d->mVariables);
    return d;
}

Blob RunLogCase(difftest::Context &ctx, uint32_t seed, bool original)
{
    std::mt19937 r(seed * 2246822519u + 5);
    BuildUploadFakes();
    gSwitches.clear();
    if (r() % 6 == 0) gSwitches["cardConfig"] = "";
    static const char *const writeLogs[] = {"on", "ON", "off", "OFF", "Off", "x", ""};
    if (r() % 2) gSwitches["writeLog"] = writeLogs[r() % 7];
    gLog.clear();
    gOpenOk = r() % 5 != 0;
    static const char *const directories[] = {"", "C:\\logs\\", "a directory name longer than the small buffer holds\\"};
    gLogDirectory = directories[r() % 3];

    alignas(8) uint8_t buffer[sizeof(Mgr)];
    Mgr *const m = ::new (buffer) Mgr;
    std::vector<Device *> devices;
    const unsigned count = r() % 5 == 0 ? 0 : 1 + r() % 3;
    for (unsigned i = 0; i < count; ++i) {
        devices.push_back(MakeLogDevice(r, i));
        m->mDevices.push_back(devices.back());
    }
    cGZPropertySetString *const settings = new cGZPropertySetString;
    settings->mRefCount = 2;
    FillMixedSet(r, *settings);
    m->mSettings.mObject = settings;
    m->mLogPath.mString.FromChar(r() % 2 ? "stale" : "");
    m->mLine.mString.FromChar(r() % 2 ? "stale line" : "");

    if (original)
        ctx.Original<void(__thiscall *)(Mgr *)>(0xcd2190)(m);
    else
        m->WriteConfigLog();
    Blob b = gLog;
    b.push_back(0x7e57);
    PushText(b, m->mLogPath.mString.ToChar());
    PushText(b, m->mLine.mString.ToChar());
    b.push_back(m->mLog.mOpen);
    b.push_back(settings->mRefCount);
    for (unsigned i = 0; i < count; ++i) {
        b.push_back(0xd0);
        DumpSet(b, &devices[i]->mApplied);
        DumpSet(b, &devices[i]->mVariables);
    }
    DumpSet(b, settings);
    svcfx::CaptureFakes(b, kValueKinds);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    m->mDevices.clear();
    for (Device *d : devices) delete d;
    m->mSettings.mObject = nullptr;
    delete settings;
    m->~Mgr();
    return b;
}

// The image's localtime wrapper (0x82fb8c) ends in the game CRT's time-zone initialisation, which asks the OS (it traps
// here): redirected to our CRT's conversion, with the epoch day and the zone variables set, as tests/report_text_date.cpp.
int __cdecl StubLocalTime(struct tm *out, const __time64_t *value) { return _localtime64_s(out, value); }

class ClockFixture {
public:
    explicit ClockFixture(difftest::Context &ctx)
        : localTime(0x82fb8c, reinterpret_cast<const void *>(&StubLocalTime)), image(ctx.image)
    {
        __time64_t zero = 0; // our CRT's one-time time-zone initialisation first
        struct tm scratch;
        _localtime64_s(&scratch, &zero);
        savedEpoch = *image.At<uint32_t>(kEpochGlobal);
        savedZone = *image.At<int32_t>(kTimeZoneGlobal);
        savedDaylight = *image.At<int32_t>(kDaylightGlobal);
        ourZone = *__timezone();
        ourDaylight = *__daylight();
        *image.At<uint32_t>(kEpochGlobal) = appbase::cRZDate::kEpochDay;
        *image.At<int32_t>(kTimeZoneGlobal) = 0;
        *image.At<int32_t>(kDaylightGlobal) = 0;
        *__timezone() = 0;
        *__daylight() = 0;
    }
    ~ClockFixture()
    {
        *image.At<uint32_t>(kEpochGlobal) = savedEpoch;
        *image.At<int32_t>(kTimeZoneGlobal) = savedZone;
        *image.At<int32_t>(kDaylightGlobal) = savedDaylight;
        *__timezone() = ourZone;
        *__daylight() = ourDaylight;
    }
    static constexpr uint32_t kEpochGlobal = 0x10cafe0, kTimeZoneGlobal = 0x10dfc98, kDaylightGlobal = 0x10dfc9c;

private:
    shape::CodePatch localTime;
    decltype(difftest::Context::image) &image;
    uint32_t savedEpoch;
    int32_t savedZone, savedDaylight, ourZone, ourDaylight;
};

} // namespace

DIFF_TEST(ConfigManager_WriteLog, 0xcd2190)
{
    HeapAllocatorScope allocator(ctx);
    difftest_alloc::GameAllocatorFixture generalAllocator;
    svcfx::Globals globals;
    globals.Set(kFrameworkCell, &F(kFramework));
    const shape::StandIn setPath(0x1c377a, shape::OurVirtualBody<cRZTextFile>(static_cast<void (cRZFile::*)(const cIGZString &)>(&cRZFile::SetPath)), &FakeSetPath);
    const shape::StandIn open(0x1c401a, shape::OurVirtualBody<cRZTextFile>(&cRZTextFile::Open), &FakeOpen);
    const shape::StandIn close(0x1c0faa, shape::OurVirtualBody<cRZTextFile>(&cRZFile::Close), &FakeClose);
    const shape::StandIn write(0x1c4347, &cRZTextFile::WriteLine, &FakeWriteLine);
    const shape::StandIn directory(0x1d0c00, &appinit::GetAppOptionText, &FakeLogDirectory);
    const shape::StandIn fileSystem(0x9c59d9, &CachedFileSystem, &FakeCachedFileSystem);
    const ClockFixture clock(ctx);
    for (uint32_t seed = 0; seed < 300; ++seed) {
        gStamp.clear();
        const Blob original = RunLogCase(ctx, seed, true);
        const std::string originalStamp = gStamp;
        gStamp.clear();
        const Blob ours = RunLogCase(ctx, seed, false);
        Compare(ctx, "log", seed, original, ours);
        // The clock is read at each call: the minute may have turned in between, never more.
        if (gStamp.size() == 5 && originalStamp.size() == 5) {
            const auto minutes = [](const std::string &s) { return std::stoi(s.substr(0, 2)) * 60 + std::stoi(s.substr(3, 2)); };
            const int apart = (minutes(gStamp) - minutes(originalStamp) + 1440) % 1440;
            if (apart > 1) ctx.Fail("log seed %u: the time stamp reads %s, the original's %s", seed, gStamp.c_str(), originalStamp.c_str());
        } else if (gStamp != originalStamp) {
            ctx.Fail("log seed %u: only one side wrote the time stamp", seed);
        }
        ++ctx.cases;
    }
    allocator.Check("log");
}
