#pragma once
// The world of the two dialogs a behaviour script opens for an object (tests/ui_object_dialog.cpp and
// tests/ui_winproc_multi_object_select_dialog.cpp): what tests/ui_phonebook_dialogs_fx.h has, and the parts only these ask
// for: object selectors with their files, a tree frame with its behaviour, the dialog primitive's parameters, a COM that
// makes the window, the pictures and the fill bar, and the tuning constants of the timeout.
//
// A function that is no slot runs through its hook row on our side (Body), so every adapter is run against the original.
#include "ui_phonebook_dialogs_fx.h"

#include "gz/cGZDrawContext.h"
#include "gz/cIGZBuffer.h"
#include "ts/cTSFloatConstants.h"
#include "ui/DialogPrimitiveParameters.h"
#include "ui/cTSObjectDialog.h"
#include "ui/cTSUIMultiObjectSelectEntryObject.h"
#include "ui/cTSWinProcMultiObjectSelectDialog.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <random>
#include <set>
#include <string>

namespace vacdlg {

inline const ClassFacts kObjectDialog{0xf8, 0x614ff3, 0x615085, {{0, 0xde18a4, 16}}};
inline const ClassFacts kSelectDialog{0x14c, 0x6f6330, 0x6f6481, {{0, 0xdefe68, 36}, {8, 0xdefefc, 4}, {0xc, 0xdeff10, 13}}};
inline const ClassFacts kSelectEntry{0x3c, 0x6f62b3, 0x6f645a, {{0, 0xdeff84, 6}, {8, 0xdeffa0, 14}}};

template <> inline const ClassFacts &FactsOf<cTSObjectDialog>() { return kObjectDialog; }
template <> inline const ClassFacts &FactsOf<cTSWinProcMultiObjectSelectDialog>() { return kSelectDialog; }
template <> inline const ClassFacts &FactsOf<cTSUIMultiObjectSelectEntryObject>() { return kSelectEntry; }

} // namespace vacdlg

namespace objdlg {

using namespace phonedlg;

constexpr uint32_t kFailed = 0xabcdef00u; // a bool's false as a callee may leave it: only al is the answer

// The groups of the string tables a script's texts may come from.
constexpr uint32_t kPrivateGroup = 0x33330001, kFileGroup = 0x33330002, kSourceFileGroup = 0x33330003,
                   kGlobalTextGroup = 0x7fd46cd0;

inline std::string Area(uint32_t rect)
{
    if (!rect) return "null";
    const auto &r = *reinterpret_cast<const cGZRect *>(rect);
    return "[" + N(r.left) + "," + N(r.top) + "," + N(r.right) + "," + N(r.bottom) + "]";
}

// ---- objects and scripts ---------------------------------------------------------------------------------------------

// An object's selector, with its master and its two files.
struct Selector : Obj {
    Obj *master = nullptr, source, file;
    Obj *sourceObj = &source, *fileObj = &file;
    uint32_t guid, sourceGroup = kSourceFileGroup, fileGroup = kFileGroup;
    bool isPortal = false;
    std::string catalogName;

    Selector(const std::string &label, uint32_t itsGuid, std::string itsName)
        : Obj(label), source(label + ".source"), file(label + ".file"), guid(itsGuid), catalogName(std::move(itsName))
    {
        GetObj<27>(master);
        Get<28>(guid);
        On<38, 0>([this](const uint32_t *) { return kFailed | (isPortal ? 1u : 0u); });
        On<49, 1>([this](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString(catalogName));
            return 1u;
        });
        GetObj<67>(sourceObj);
        GetObj<70>(fileObj);
        source.Get<11>(sourceGroup);
        file.Get<11>(fileGroup);
    }
};

// An object on the lot, with id lists by index.
struct LotObject : Obj {
    int16_t id;
    Obj *selector;
    std::map<int32_t, ObjectIds> lists;

    LotObject(const std::string &label, int16_t itsId, Obj *itsSelector) : Obj(label), id(itsId), selector(itsSelector)
    {
        On<47, 0>([this](const uint32_t *) { return 0x7b7b0000u | static_cast<uint16_t>(id); }); // only ax is the answer
        GetObj<61>(selector);
        On<265, 1>([this](const uint32_t *a) {
            const auto found = lists.find(static_cast<int32_t>(a[0]));
            return found == lists.end() ? 0u : U(&found->second);
        });
    }
    void SetList(int32_t index, std::initializer_list<int16_t> list)
    {
        difftest::NotCounted quiet;
        lists[index] = ObjectIds(list);
    }
    std::string ListText(int32_t index) const
    {
        const auto found = lists.find(index);
        std::string text = name + " list " + N(index) + ":";
        if (found == lists.end()) return text + " none";
        for (int16_t value : found->second) text += " " + N(value);
        return text;
    }
};

// ---- pictures --------------------------------------------------------------------------------------------------------

struct Canvas : Buffer {
    cGZRect bounds;
    cGZColorType color{7, 32};
    bool initOk = true;
    uint32_t extraWidth = 0, extraHeight = 0; // Init makes it this much larger than it was asked to

    Canvas(const std::string &label, uint32_t w, uint32_t h, int32_t left = 0, int32_t top = 0) : Buffer(label, w, h)
    {
        bounds = {left, top, left + static_cast<int32_t>(w), top + static_cast<int32_t>(h)};
        On<3, 4>([this](const uint32_t *a) {
            Log(name + ".Init(" + N(a[0]) + "," + N(a[1]) + "," + N(a[2]) + "," + N(a[3]) + ")");
            if (!initOk) return kFailed;
            width = a[0] + extraWidth;
            height = a[1] + extraHeight;
            bounds = {0, 0, static_cast<int32_t>(width), static_cast<int32_t>(height)};
            return 1u;
        });
        On<12, 0>([this](const uint32_t *) { return U(&bounds); });
        On<15, 1>([this](const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(a[0]), &color, sizeof color);
            return a[0];
        });
    }
};

struct DrawContext : Obj {
    explicit DrawContext(const std::string &label) : Obj(label)
    {
        faces[cIGZDrawContext::kIid] = this;
        On<17, 1>([](const uint32_t *a) { return Log("draw on " + NameOf(a[0])), 0u; });
        On<21, 1>([](const uint32_t *a) { return Log("colour " + X(a[0])), 0u; });
        On<22, 1>([](const uint32_t *a) { return Log("blend mode " + N(a[0])), 0u; });
        On<23, 1>([](const uint32_t *a) { return Log("premultiplied " + N(a[0] & 0xff)), 0u; });
        On<24, 1>([](const uint32_t *a) { return Log("modulate " + N(a[0] & 0xff)), 0u; });
        On<39, 3>([](const uint32_t *a) {
            Log("draw " + NameOf(a[0]) + " " + Area(a[1]) + " to " + Area(a[2]));
            return 0u;
        });
    }
};

// ---- the world -------------------------------------------------------------------------------------------------------

struct ObjectWorld;
inline ObjectWorld *gObjectWorld = nullptr;

struct ObjectWorld : PhoneWorld {
    Obj com{"com"}, system{"system"}, constants{"constants"}, segment{"segment"};
    Selector targetSelector{"targetSelector", 0x101, "the target"}, stackSelector{"stackSelector", 0x202, "the stack object"},
        masterSelector{"masterSelector", 0x203, "its master"}, ownerSelector{"ownerSelector", 0x303, "the owner"},
        namedSelector{"namedSelector", 0x404, "the named one"};
    // A picture is drawn of a selector's master: one each, so the log says whose picture it is.
    Selector targetMaster{"targetMaster", 0x501, "the target's"}, ownerMaster{"ownerMaster", 0x503, "the owner's"},
        namedMaster{"namedMaster", 0x504, "the named one's"};
    Selector *targetSelectorObj = &targetSelector;
    Obj *stackSelectorObj = &stackSelector, *ownerSelectorObj = &ownerSelector;
    std::map<uint32_t, std::function<Obj *()>> classes; // what the COM makes
    std::map<uint32_t, uint32_t> handles;               // guids of objects on the lot
    std::array<int16_t, 5> arguments{};                 // the target's
    bool logEmptyTexts = true;                          // with an empty text's tokens expanded
    Obj *named = nullptr;                               // what the tokens name
    uint32_t privateGroup = kPrivateGroup;

    // The timeout's constants.
    std::map<std::string, float> tuning;
    bool tuningDirty = false;

    // The picture's parts.
    bool haveThumbnail = true, isPrebuilt = false;
    uint32_t thumbnailWidth = 40, thumbnailHeight = 40;
    int32_t thumbnailLeft = 0, thumbnailTop = 0;
    cGZColorType thumbnailColor{7, 32};
    std::map<uint32_t, std::pair<uint32_t, uint32_t>> imageSizes;

    explicit ObjectWorld(difftest::Context &ctx) : PhoneWorld(ctx)
    {
        gObjectWorld = this;
        com.On<3, 3>([this](const uint32_t *a) {
            Log("make " + X(a[0]));
            const auto found = classes.find(a[0]);
            Obj *const object = found == classes.end() ? nullptr : found->second();
            if (object && object->Query(a[1], a[2])) return 0xabcdef01u;
            return kFailed; // without touching the out pointer, as the COM does for a class it does not know
        });

        target.On<61, 0>([this](const uint32_t *) { return U(targetSelectorObj); });
        target.On<19, 1>([this](const uint32_t *a) {
            if (a[0] >= arguments.size()) std::abort(); // no such argument
            return 0x7b7b0000u | static_cast<uint16_t>(arguments[a[0]]); // only ax is the answer
        });
        target.On<262, 5>([this](const uint32_t *a) {
            auto &text = *reinterpret_cast<cRZString *>(a[0]);
            if (logEmptyTexts || !text.mString.empty())
                Log("expand '" + text.mString + "' for " + N(static_cast<int32_t>(a[1])) + " at " + NameOf(a[2]) + "," +
                    X(a[3]) + (a[4] ? ",named" : ""));
            if (!text.mString.empty()) text.mString += "+";
            if (a[4] && named) Put(a[4], named);
            return 0u;
        });
        stackObject.On<61, 0>([this](const uint32_t *) { return U(stackSelectorObj); });
        stackSelector.master = &masterSelector;
        masterSelector.master = &masterSelector;
        targetSelector.master = &targetMaster;
        ownerSelector.master = &ownerMaster;
        namedSelector.master = &namedMaster;

        frameOwner.On<11, 0>([this](const uint32_t *) { return privateGroup; });
        records[0x4000] = &ownerSelector;
        definitions.On<15, 1>([this](const uint32_t *a) {
            Log("selector of " + NameOf(a[0]));
            return U(ownerSelectorObj);
        });
        globalsFileGroup = kGlobalTextGroup;
        objects.On<43, 1>([this](const uint32_t *a) { return handles.count(a[0]) ? 0x10u : 0u; });

        thumbnails.On<11, 7>([this](const uint32_t *a) {
            Log("Sim thumbnail(" + X(a[0]) + "," + N(a[1]) + "," + N(a[2]) + "," + N(a[5] & 0xff) + "," + N(a[6] & 0xff) + ")");
            return MakeThumbnail(a[3], a[4]);
        });
        thumbnails.On<17, 7>([this](const uint32_t *a) {
            Log("realtime Sim thumbnail(" + X(a[0]) + "," + N(a[1]) + "," + N(a[2]) + "," + N(a[5] & 0xff) + "," + X(a[6]) + ")");
            return MakeThumbnail(a[3], a[4]);
        });
        thumbnails.On<29, 8>([this](const uint32_t *a) {
            Log("catalogue thumbnail(" + NameOf(a[1]) + "," + N(a[2]) + "," + N(a[3]) + "," + N(a[6] & 0xff) + "," + N(a[7]) +
                ")");
            *reinterpret_cast<uint8_t *>(a[0]) = isPrebuilt ? 1 : 0;
            return MakeThumbnail(a[4], a[5]);
        });
        thumbnails.On<34, 7>([this](const uint32_t *a) {
            Log("object thumbnail(" + NameOf(a[0]) + "," + N(a[1]) + "," + N(a[2]) + "," + N(a[5] & 0xff) + "," + N(a[6]) + ")");
            thumbnailWidth = a[1], thumbnailHeight = a[2];
            return MakeThumbnail(a[3], a[4]);
        });

        // The constants client has a table of its own, without IUnknown's slots.
        system.On<65, 0>([this](const uint32_t *) { return U(&constants); });
        constants.On<0, 0>([this](const uint32_t *) { return U(&segment); });
        constants.On<1, 0>([](const uint32_t *) { return 0x7b7b0123u; }); // only ax is the answer
        cells.Set(0x10cc290, &system);
        SetTimeouts(1000, 10);

        for (uint32_t group : {kPrivateGroup, kFileGroup, kSourceFileGroup, kGlobalTextGroup})
            for (uint16_t entry = 1; entry <= 12; ++entry)
                Text_(group, 0x12d, entry, "text " + N(entry) + " of " + X(group));
        for (uint16_t entry = 1; entry <= 4; ++entry) Text_(0x7fa7dc7c, 0x8e, entry, "standard label " + N(entry));

        watched.insert(watched.end(), {&com, &system, &constants, &segment, &targetSelector, &stackSelector, &masterSelector,
                                       &ownerSelector, &namedSelector, &targetMaster, &ownerMaster, &namedMaster,
                                       &stackObject, &target, &frame, &frameOwner});
        gLog.clear();
    }
    ~ObjectWorld() { gObjectWorld = nullptr; }

    void SetTimeouts(uint32_t base, uint32_t perCharacter)
    {
        cells.Set(0x10dc514, base);
        cells.Set(0x10dc518, perCharacter);
    }
    uint32_t MakeThumbnail(uint32_t iid, uint32_t out)
    {
        if (!haveThumbnail) return Put(out, nullptr), kFailed;
        Canvas &image = Make<Canvas>("thumbnail", thumbnailWidth, thumbnailHeight, thumbnailLeft, thumbnailTop);
        image.color = thumbnailColor;
        return fuzz::DirtyBool(image.Query(iid, out));
    }
    LotObject &AddObject(int16_t id, uint32_t guid, const std::string &catalogName)
    {
        LotObject &object = Make<LotObject>("object" + N(id), id, &Make<Selector>("selector" + N(id), guid, catalogName));
        lotObjectById[id] = &object;
        return object;
    }
};

// ---- stand-ins for callees with tests of their own -------------------------------------------------------------------

inline cIGZCOM *__cdecl StandObjectCOM() { return gObjectWorld->com.As<cIGZCOM>(); }

inline bool __cdecl StandLoadCanvas(uint32_t instance, uint32_t iid, void **out, uint32_t group)
{
    Log("LoadUIImage(" + X(instance) + "," + X(group) + ")");
    if (gWorld->missingImages.count(instance)) return false;
    const auto size = Find(gObjectWorld->imageSizes, instance);
    return gWorld->Make<Canvas>("image" + X(instance), size.first ? size.first : 48, size.second ? size.second : 44)
               .Query(iid, U(out)) != 0;
}

inline void __fastcall StandLoadConstants(cTSFloatConstants *self, void *, void *segment, uint32_t instance)
{
    Log("constants.Load(" + NameOf(U(segment)) + "," + X(instance) + ")");
    self->SetDirty(gObjectWorld->tuningDirty);
}
inline float __fastcall StandGetConstant(cTSFloatConstants *, void *, const char *name, float defaultValue, bool add)
{
    Log(std::string("constants.Get(") + name + "," + std::to_string(defaultValue) + "," + N(add) + ")");
    const auto found = gObjectWorld->tuning.find(name);
    return found == gObjectWorld->tuning.end() ? defaultValue : found->second;
}
inline void __fastcall StandSaveConstants(cTSFloatConstants *, void *, void *segment, uint32_t instance)
{
    Log("constants.Save(" + NameOf(U(segment)) + "," + X(instance) + ")");
}

template <class M> void *ConstantsBody(M member)
{
    const cTSFloatConstants constants;
    void *const *table;
    std::memcpy(&table, &constants, sizeof table);
    return shape::VirtualMemberCode(member, table);
}

struct ObjectStands : Stands {
    shape::StandIn objectCom{0x1ae18d, &GZCOM, &StandObjectCOM};
    shape::StandIn canvas{0x743877, &ui_image::LoadUIImageResource, &StandLoadCanvas};
    shape::StandIn loadConstants{0x4df4a0, ConstantsBody(&cTSFloatConstants::Load), &StandLoadConstants};
    shape::StandIn getConstant{0x4df320, ConstantsBody(&cTSFloatConstants::GetFloat), &StandGetConstant};
    shape::StandIn saveConstants{0x4df880, ConstantsBody(&cTSFloatConstants::Save), &StandSaveConstants};
};

// ---- the scenarios' tools --------------------------------------------------------------------------------------------

// The function at `rva` on the route's side: the original's, or what its hook row installs.
template <class Fn> Fn *Body(difftest::Context &ctx, Route route, uint32_t rva)
{
    if (route == Route::kOriginal) return ctx.Original<Fn *>(rva);
    const HookSpec *const hook = hookedtable::HookAt(rva);
    if (!hook) {
        std::fprintf(stderr, "objdlg: no hook row for 0x%x\n", rva);
        std::abort();
    }
    return reinterpret_cast<Fn *>(hook->replacement);
}

// The deleting destructor (slot `slot` of the first face) on every route: what it returns, that it frees the block for an
// odd flag only, and that it lets go of what `fill` gave the object.
template <class T>
void CheckDeletingSlot(difftest::Context &ctx, const std::string &name, unsigned slot,
                       const std::function<void(T &, World &)> &fill)
{
    const ClassFacts &facts = FactsOf<T>();
    for (uint32_t flags : {0u, 1u, 2u, 3u}) {
        std::vector<std::string> original;
        for (Route route : kRoutes) {
            ObjectWorld world(ctx);
            gLog.clear();
            std::vector<std::unique_ptr<hookedtable::HookedTable>> tables;
            difftest::AllocationCounter counter;
            auto *const memory = static_cast<uint8_t *>(::operator new(facts.size));
            std::memset(memory, 0, facts.size);
            if (route == Route::kOriginal) {
                ctx.Original<void *(__thiscall *)(void *)>(facts.constructor)(memory);
            } else {
                ::new (static_cast<void *>(memory)) T;
            }
            if (route == Route::kHooked) {
                difftest::NotCounted quiet;
                for (const FaceTable &face : facts.faces) {
                    tables.push_back(std::make_unique<hookedtable::HookedTable>(face.rva, face.slots));
                    const uint32_t word = tables.back()->Word();
                    std::memcpy(memory + face.offset, &word, sizeof word);
                }
            }
            fill(*reinterpret_cast<T *>(memory), world);
            bool freed;
            void *result;
            gLogReleases = true;
            {
                difftest::FreeRecorder frees;
                result = CallSlot<void *>(memory, slot, flags);
                frees.Stop();
                freed = frees.Freed(memory);
            }
            gLogReleases = false;
            Log(std::string(result == memory ? "itself" : "another") + (freed ? ", freed" : ", kept"));
            if (!freed) ::operator delete(memory);
            world.LogReferences();
            const int64_t blocks = counter.Blocks();
            Expect(ctx, 0, static_cast<uint32_t>(blocks), name + ": blocks left (" + RouteName(route) + ")");
            if (route == Route::kOriginal) original = gLog;
            else SameLogs(ctx, name + " deleting (" + RouteName(route) + ")", original, gLog);
        }
    }
}

// The factory at `rva`: the new object's size, its references through the face it returns, and its end with the last one.
template <class T, class Face>
void CheckFactory(difftest::Context &ctx, uint32_t rva, uint32_t faceOffset,
                  const std::function<void(const T &)> &state)
{
    std::vector<std::string> original;
    for (Route route : {Route::kOriginal, Route::kHooked}) {
        ObjectWorld world(ctx);
        gLog.clear();
        difftest::AllocationCounter counter;
        Face *const face = Body<Face *__cdecl()>(ctx, route, rva)();
        auto *const object = reinterpret_cast<T *>(U(face) - faceOffset);
        Log("size " + N(static_cast<int32_t>(_msize(object))));
        state(*object);
        Log("references " + N(static_cast<int32_t>(CallSlot<uint32_t>(face, 1))) + " " +
            N(static_cast<int32_t>(CallSlot<uint32_t>(face, 1))) + " " + N(static_cast<int32_t>(CallSlot<uint32_t>(face, 2))));
        {
            difftest::FreeRecorder frees;
            CallSlot<uint32_t>(face, 2); // the last one
            frees.Stop();
            Log(frees.Freed(object) ? "gone" : "still there");
        }
        const int64_t blocks = counter.Blocks();
        Expect(ctx, 0, static_cast<uint32_t>(blocks), "blocks left by what the factory made");
        if (route == Route::kOriginal) original = gLog;
        else SameLogs(ctx, "factory " + X(rva), original, gLog);
    }
}

} // namespace objdlg
