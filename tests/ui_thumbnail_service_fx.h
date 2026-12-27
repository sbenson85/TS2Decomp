#pragma once
// What the differential tests of cTSUIThumbnailService share (ui_thumbnail_service_slice1.cpp and _slice2.cpp): the world of
// recording fakes a service works in, the service itself, the stand-ins, and Compare, which runs one call on both sides.
// The header comments of the two files say what is faked, stood in for and narrowed.
#include "code_patch.h"
#include "difftest.h"
#include "drawfx_core.h"
#include "shape.h"
#include "ts_services_fixture.h" // AllocatorScope

#include "cas/cTSModelMaterialEntry.h"
#include "gz/cGZBuffer.h"
#include "gz/cGZGimexFactory.h" // cIGZGimexFactory
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPersistBufferResource.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceKeyFilter.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "rz/MessageIdSet.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cEdithMTObject.h"
#include "ts/cTSNeighborhoodDataImportExportContext.h"
#include "ts/cTSPersistDBSegmentT.h"
#include "ts/cTSPerson.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIThumbnailService.h"

#include <array>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <map>
#include <memory>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using drawfx::Fake;
using drawfx::Iface;
using drawfx::Note;
using drawfx::Ptr;
using drawfx::Ret;
using drawfx::Slot;
using Service = cTSUIThumbnailService;
using A = cTSUIThumbnailServiceAdapters;
using U = uint32_t;

// ---- the fakes' interfaces ----

struct Used {
    unsigned slot;
    const char *name;
    const char *kinds;
};
constexpr unsigned CountWords(const char *kinds)
{
    unsigned n = 0;
    for (; *kinds; ++kinds)
        if (*kinds < '0' || *kinds > '9') ++n;
    return n;
}
template <size_t N> constexpr std::array<Slot, N> Slots(std::initializer_list<Used> used)
{
    std::array<Slot, N> out{};
    for (Slot &s : out) s = Slot{0, Ret::Int, false, "", ""};
    out[0] = Slot{2, Ret::Int, true, "QueryInterface", "ua"};
    out[1] = Slot{0, Ret::Int, true, "AddRef", ""};
    out[2] = Slot{0, Ret::Int, true, "Release", ""};
    for (const Used &u : used) out[u.slot] = Slot{uint8_t(CountWords(u.kinds)), Ret::Int, true, u.name, u.kinds};
    return out;
}
#define FAKE_IFACE(id, count, ...)                                                                                   \
    constexpr auto id##Slots = Slots<count>({__VA_ARGS__});                                                          \
    constexpr Iface id = {#id, count, id##Slots.data(), false, drawfx::kTestTable}

FAKE_IFACE(kBuffer, 40, {3, "Init", "uuuu"}, {6, "Lock", "u"}, {7, "Unlock", "u"}, {9, "GetWidth", ""}, {10, "GetHeight", ""},
           {12, "GetBoundsPtr", ""}, {13, "GetMemoryUsage", ""}, {15, "GetNativeColorType", "a"}, {18, "Fill", "ur"},
           {29, "Blt", "arrr"});
FAKE_IFACE(kCom, 13, {3, "GetClassObject", "uua"});
FAKE_IFACE(kManager, 54, {3, "GetResource", "W4uaua"}, {10, "ForgetResource", "W4"}, {15, "TestForKey", "W4"},
           {20, "RegisterFactory", "uua"}, {21, "UnregisterFactory", "u"}, {22, "FindFactoryByType", "ua"},
           {27, "AddSegment", "a"}, {30, "RemoveSegment", "a"}, {34, "FindSegmentWithKey", "W4a"});
FAKE_IFACE(kPersist, 75, {3, "GetResourceManager", ""}, {5, "GetResource", "W4uauu"}, {11, "GetGroupIdForPath", "S"},
           {12, "GetGroupIdForNameChars", "s"}, {13, "GetGroupIdForFileName", "a"}, {21, "OpenSegmentFromValues", "uaussuu"},
           {25, "ReleaseSegmentsForFile", "Su"}, {34, "FindSegment", "W4ua"}, {37, "CopyResource", "W4aW4a"},
           {49, "FlushRollbackSegments", "a"}, {50, "CommitSegmentsWithBackup", "au"});
FAKE_IFACE(kFile, 14, {3, "GetPersistDBSegment", ""}, {4, "GetSegmentGroup", ""}, {6, "GetKind", ""});
FAKE_IFACE(kSegment, 33, {9, "Close", ""}, {10, "Flush", ""}, {11, "GetPath", "a"}, {19, "GetResourceKeyList", "aa"},
           {20, "TestForRecord", "W4"}, {22, "OpenRecord", "W4au"},
           {23, "CreateNewRecord", "W4a"}, {24, "CloseRecord", "a"}, {25, "AbortRecord", "a"}, {26, "DeleteRecord", "W4"});
FAKE_IFACE(kRecord, 19, {6, "Close", ""}, {7, "Abort", ""});
FAKE_IFACE(kImageResource, 6, {4, "QueryBuffer", "ua"}, {5, "SetBuffer", "a"});
FAKE_IFACE(kResource, 12, {3, "GetKey", "a"}, {4, "SetKey", "W4"});
FAKE_IFACE(kResourceFactory, 7, {3, "CreateInstance", "auaua"}, {4, "CreateInstanceByType", "uuauu"}, {6, "Write", "aa"});
FAKE_IFACE(kFactory, 10, {3, "GetResourceFactory", ""}, {4, "Init", ""}, {5, "Shutdown", ""}, {6, "SetContext", "a"},
           {7, "ResolveKey", "W4"}, {8, "RenderWithProperties", "uauuua"}, {9, "Render", "uuua"});
FAKE_IFACE(kContext, 21, {5, "AddMaterial", "a"}, {6, "ClearMaterials", ""}, {7, "SetModelName", "S"},
           {9, "SetModelGroup", "u"}, {11, "SetSelector", "a"}, {13, "SetProduct", "a"}, {15, "SetScene", "a"},
           {17, "SetSize", "uu"},
           {18, "ResetSize", ""});
FAKE_IFACE(kSelector, 79, {4, "GetDefinition", ""}, {18, "GetBehavior", ""}, {27, "GetMaster", ""}, {28, "GetGUID", ""},
           {67, "GetSourceFileRef", ""}, {75, "GetPersistResource", ""}, {76, "GetModelGroup", ""});
FAKE_IFACE(kDefinition, 8, {3, "GetField", "u"}, {5, "GetWordField", "u"});
FAKE_IFACE(kBehavior, 41, {39, "CheckFramework", "uua"});
FAKE_IFACE(kFileRef, 32, {11, "GetGroup", ""});
FAKE_IFACE(kMaterial, 14, {3, "GetMaterialBase", ""}, {5, "GetModelName", "a"}, {6, "GetSubsetName", "a"});
FAKE_IFACE(kMaterialBase, 20, {13, "GetName", ""});
FAKE_IFACE(kObject, 192, {13, "GetAttribute", "u"}, {61, "GetObjectInfo", ""}, {104, "ForwardsPrimitives", ""});
FAKE_IFACE(kTile, 16, {6, "GetHost", ""}, {11, "GetMainObject", ""});
FAKE_IFACE(kPerson, 12, {8, "GetSimObject", ""});
FAKE_IFACE(kController, 40, {6, "GetNeighborhoodInfo", ""});
FAKE_IFACE(kNeighborhood, 25, {8, "GetFilePrefix", ""}, {12, "GetNumber", ""}, {14, "HasFlags", "u"},
           {24, "AsPersistResource", ""});
FAKE_IFACE(kGlobals, 40, {8, "GetNeighborhoodManager", ""}, {10, "GetNeighborManager", ""},
           {23, "GetGameStateController", ""});
FAKE_IFACE(kNeighbors, 24, {16, "GetNeighbor", "ub"});
FAKE_IFACE(kNeighbor, 20, {15, "GetPersonDataId", ""});
FAKE_IFACE(kMessage, 37, {4, "GetType", ""}, {5, "SetType", "u"}, {8, "HasData1", ""}, {9, "GetData1", ""},
           {11, "SetData1", "u"}, {16, "SetData2", "u"}, {21, "SetData3", "u"},
           {29, "GetString", "ua"});
FAKE_IFACE(kMessageServer, 14, {4, "MessagePost", "ab"});
FAKE_IFACE(kProduct, 35, {25, "GetThumbnailKey", "uaa"});
FAKE_IFACE(kUnknown, 3, {0, "QueryInterface", "ua"});
FAKE_IFACE(kFrameWork, 6, {5, "GetSystemService", "uua"});
FAKE_IFACE(kDirectoryFiles, 20, {3, "AsPersistDBSegment", ""}, {4, "Init", ""}, {5, "Shutdown", ""}, {9, "SetPath", "S"},
           {12, "GetExtensionMap", ""}, {16, "SetHashNameInstances", "b"}, {19, "KeyFromFileName", "SSa"});
FAKE_IFACE(kExtensionMap, 4, {3, "AddExtension", "uS"});
FAKE_IFACE(kLot, 6, {5, "GetSize", "aa"});
FAKE_IFACE(kImageWriter, 20, {19, "WriteDBRecord", "auau"});
FAKE_IFACE(kImportContext, 13, {12, "QueryHeld", "ua"});
FAKE_IFACE(kNeighborhoodContext, 31, {30, "AsFamilyContext", ""});
FAKE_IFACE(kFamilyContext, 26, {25, "GetMappedFamilyId", "ua"});
FAKE_IFACE(kNeighborhoodManager, 13, {10, "GetByName", "s"}, {12, "GetNamedList", "sa"});
// A catalogue product's faces: its own (every kind's slots together), its identity and its wall part.
FAKE_IFACE(kProductOwn, 14, {1, "GetSelector", ""}, {4, "RoofKey", ""}, {6, "PatternType or FireplaceKey", ""},
           {7, "RoofPatternKey or Kind", ""}, {13, "PartKey or AwningKey", ""});
FAKE_IFACE(kProductIdentity, 5, {2, "GetKey", ""});
FAKE_IFACE(kProductEntry, 42, {23, "PartKey", ""}, {41, "PictureVariant", ""});
FAKE_IFACE(kFace, 64, {7, "GetFamilyThumbnail", "uua"}, {10, "GetScaledSelectorThumbnail", "auuuabb"},
           {9, "GetScaledPersonThumbnail", "auuuabb"}, {11, "GetScaledSimThumbnail", "uuuuabb"},
           {13, "GetPersonThumbnail", "aua"},
           {14, "GetSelectorThumbnail", "aua"}, {15, "GetSimThumbnail", "uua"}, {19, "RemoveSelectorThumbnail", "a"},
           {20, "RemoveSimThumbnail", "u"}, {22, "GetScaledSelectorShadow", "auuuuuabb"},
           {23, "GetScaledSimShadow", "uuuuuuabb"}, {25, "GetSelectorShadow", "aua"}, {26, "GetSimShadow", "uua"},
           {27, "GetScaledMaterialThumbnail", "aaauuuabu"}, {28, "GetMaterialThumbnail", "aaaua"},
           {30, "RenderScaledSelectorThumbnail", "auuuabu"}, {32, "RenderSelectorThumbnail", "auau"},
           {39, "RemoveObjectThumbnail", "aaa"}, {44, "GetLotThumbnail", "uaua"}, {46, "GetLotPicture", "W4aua"},
           {48, "StoreThumbnail", "W4auu"}, {49, "EncodeLotPicture", "uubb"}, {52, "GetNeighborhoodThumbnail", "aua"},
           {59, "GetResourceThumbnail", "W4uuuab"}, {60, "GetKeyThumbnail", "W4ua"},
           {61, "GetScaledPrebuiltThumbnail", "auuuaub"}, {62, "GetPrebuiltThumbnail", "auau"});

// ---- the world ----

constexpr uint32_t kPersistCell = 0x10faf6c, kManagerCell = 0x10f51a8, kMessageServerCell = 0x10f519c;
constexpr uint32_t kControllerCell = 0x10cc2a8, kGlobalsCell = 0x10cc288, kFrameworkCell = 0x10c9378;
constexpr uint32_t kGroups[] = {0x5e1f0001, 0x5e1f0002};
constexpr uint32_t kTypes[] = {Service::kSimHeadType, Service::kSimShadowType, Service::kFamilyType, Service::kObjectType};
constexpr unsigned kBuffers = 16;
constexpr unsigned kObjectTableSize = 300;

enum Option : uint32_t {
    kNullServices = 1, // the persist system and the caches may be missing
    kWithFrameWork = 2,
    kWithController = 4, // the game state controller is always there
};

// A face of a catalogue product: its table, and its virtual base table (offsets from the word that points to it).
struct ProductFace {
    void *table;
    const int32_t *bases;
    int32_t offsets[5];

    void Base(unsigned index, const void *face)
    {
        bases = offsets;
        offsets[index] = int32_t(shape::P(face) - shape::P(&bases));
    }
};
enum ProductBase : unsigned { kUnknownBase = 1, kMaterialFaceBase = 2, kIdentityBase = 3, kEntryBase = 4 };

struct World {
    std::mt19937 args;   // the call's arguments and the object's state
    std::mt19937 script; // the fakes' answers, in call order

    Fake buffer[kBuffers], com, manager, persist, file, segment, record, imageResource, resource, resourceFactory,
        imageFactory, factory[4], context, selector, master, definition, behavior, fileRef, material[2], materialBase[2],
        object, mainObject, simObject, tile, hostTile, person, controller, neighborhood, globals, neighbors, neighbor, message,
        messageServer, product, scene, properties, face, framework, directoryFiles, extensionMap, lot, writer, stream,
        importContext, neighborhoodContext, familyContext, package, packageSegment, neighborhoodManager, attached[2], sent,
        kept, productUnknown, productMaterial, productOwn, productIdentity, productEntry;
    ProductFace materialFace, ownFace;
    uint32_t productIid;                       // the one interface the product has
    std::vector<cGZPersistResourceKey> listed; // the keys of a segment
    unsigned nextBuffer;
    void *objectTable[3][kObjectTableSize];
    Fake *override_[2]; // what an object's recolour slots answer

    alignas(8) uint8_t memory[sizeof(Service)];
    void *out;
    uint8_t flag[4];

    Service *service() { return reinterpret_cast<Service *>(memory); }
    cITSUIThumbnailService *serviceFace() { return service(); }

    uint32_t Below(uint32_t n) { return args() % n; }
    bool Chance(uint32_t percent) { return args() % 100 < percent; }
    template <size_t N> uint32_t Of(const uint32_t (&list)[N]) { return list[args() % N]; }
    // A bool argument, with junk above its byte.
    uint32_t Flag() { return (Chance(50) ? 1u : 0u) | (Chance(50) ? 0x5a5a5a00u : 0u); }
    Fake *Or(Fake &fake, uint32_t percentNull) { return Chance(percentNull) ? nullptr : &fake; }
    // A byte answer with junk above it.
    uint32_t Truth(uint32_t percent)
    {
        static const uint32_t yes[] = {1, 0x101, 0xab01}, no[] = {0, 0x100, 0xcafe0000};
        const bool answer = script() % 100 < percent;
        const uint32_t junk = script() % 3;
        return answer ? yes[junk] : no[junk];
    }
};
World gW;
std::string gNames[4];                // model name in the behaviour, model name of a recolour, subset, base name
std::unique_ptr<cRZString> gPrefix;   // the neighbourhood's file prefix
std::string gPath;                    // a segment's path

bool Yes(uint32_t answer) { return (answer & 0xff) != 0; }
void Give(uint32_t out, Fake &fake)
{
    ++fake.refs;
    void *const object = &fake;
    std::memcpy(reinterpret_cast<void *>(uintptr_t(out)), &object, sizeof(object));
}
void SetBufferSize(Fake &b, uint32_t width, uint32_t height)
{
    b.value[4] = b.value[5] = 0;
    b.value[6] = width;
    b.value[7] = height;
}
Fake &NextBuffer() { return gW.buffer[gW.nextBuffer++ % kBuffers]; }
// Answers the script's yes or no, and hands `fake` out with a yes.
uint32_t GiveIf(uint32_t percent, uint32_t out, Fake &fake)
{
    const uint32_t answer = gW.Truth(percent);
    if (Yes(answer)) Give(out, fake);
    return answer;
}

uint32_t __fastcall MaterialOverrideAt(Fake *self, void *, uint32_t index)
{
    Note("GetMaterialOverrideAt", {self->id, index});
    return shape::P(index < 2 ? gW.override_[index] : nullptr);
}

const char *const kModelNames[] = {"", "embedded", "Embedded", "chair", "embeddedChair", "a model whose name is long enough"};
const char *const kPartNames[] = {"", "fabric", "a subset name longer than fifteen"};

void BuildBuffers()
{
    static const uint32_t formats[][2] = {{8, 32}, {5, 16}, {9, 32}};
    static const uint32_t sizes[] = {0, 1, 2, 3, 63, 64, 65, 127, 128, 129, 255, 256, 511, 1024, 4096};
    for (unsigned i = 0; i < kBuffers; ++i) {
        Fake &b = gW.buffer[i];
        b.Reset<kBuffer>(300 + i);
        const uint32_t *format = formats[gW.Below(3)];
        b.value[0] = format[0];
        b.value[1] = format[1];
        SetBufferSize(b, gW.Chance(50) ? gW.Of(sizes) : gW.Below(700), gW.Chance(50) ? gW.Of(sizes) : gW.Below(700));
        b.Returns(13, gW.Chance(20) ? 2000001u : gW.Below(900000));
        b.AddFace(cIGZBuffer::kIid, b);
        b.On(3, [](Fake &self, const uint32_t *a) {
            SetBufferSize(self, a[0], a[1]);
            self.value[0] = a[2];
            self.value[1] = a[3];
            return gW.Truth(93);
        });
        b.On(6, [](Fake &, const uint32_t *) { return gW.Truth(85); });
        b.On(9, [](Fake &self, const uint32_t *) { return self.value[6]; });
        b.On(10, [](Fake &self, const uint32_t *) { return self.value[7]; });
        b.On(12, [](Fake &self, const uint32_t *) { return shape::P(&self.value[4]); });
        b.On(15, [](Fake &self, const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), self.value, 8);
            return a[0];
        });
    }
}

void BuildFiles()
{
    gW.com.Reset<kCom>(200);
    gW.com.On(3, [](Fake &, const uint32_t *a) {
        if (a[0] == cGZBuffer::kClassId) return GiveIf(93, a[2], NextBuffer());
        if (a[0] == cITSUIThumbnailFactoryContext::kClassId) return GiveIf(85, a[2], gW.context);
        if (a[1] == cIGZMessage2Standard::kIid) return GiveIf(85, a[2], gW.message);
        return GiveIf(85, a[2], gW.factory[(a[0] >> 4) % 4]);
    });

    gW.manager.Reset<kManager>(201);
    gW.manager.On(3, [](Fake &, const uint32_t *a) { return GiveIf(40, a[2], gW.imageResource); });
    gW.manager.On(15, [](Fake &, const uint32_t *) { return gW.Truth(35); });
    gW.manager.On(20, [](Fake &, const uint32_t *) { return gW.Truth(80); });
    gW.manager.On(21, [](Fake &, const uint32_t *) { return gW.Truth(80); });
    gW.manager.On(22, [](Fake &, const uint32_t *a) {
        return GiveIf(90, a[1], a[0] == Service::kImageType ? gW.imageFactory : gW.resourceFactory);
    });
    gW.manager.On(34, [](Fake &, const uint32_t *a) { return GiveIf(60, a[1], gW.segment); });

    gW.persist.Reset<kPersist>(202);
    gW.persist.Returns(3, &gW.manager);
    gW.persist.Returns(13, gW.args());
    gW.persist.On(34, [](Fake &, const uint32_t *a) {
        return GiveIf(75, a[2], a[1] == cITSPersistDBSegment::kIid ? gW.file : gW.segment);
    });
    gW.file.Reset<kFile>(203);
    gW.file.Returns(3, &gW.segment);
    gW.file.Returns(6, gW.Chance(75) ? 1u : gW.Below(3));
    gW.segment.Reset<kSegment>(204);
    gW.segment.On(10, [](Fake &, const uint32_t *) { return gW.Truth(70); });
    gW.segment.On(20, [](Fake &, const uint32_t *) { return gW.Truth(50); });
    gW.segment.On(22, [](Fake &, const uint32_t *a) { return GiveIf(70, a[1], gW.record); });
    gW.segment.On(23, [](Fake &, const uint32_t *a) { return GiveIf(80, a[1], gW.record); });
    gW.segment.On(26, [](Fake &, const uint32_t *) { return gW.Truth(70); });
    gW.record.Reset<kRecord>(205);
    gW.imageResource.Reset<kImageResource>(206);
    gW.imageResource.On(4, [](Fake &, const uint32_t *a) { return GiveIf(70, a[1], NextBuffer()); });
    gW.resource.Reset<kResource>(207);
    gW.resource.AddFace(cIGZPersistBufferResource::kIid, gW.imageResource);
    for (uint32_t i = 0; i < 4; ++i) gW.resource.value[i] = gW.args();
    gW.resource.On(3, [](Fake &self, const uint32_t *a) {
        std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), self.value, 16);
        return a[0];
    });

    gW.resourceFactory.Reset<kResourceFactory>(208);
    if (gW.Chance(85)) gW.resourceFactory.AddFace(cITSUIThumbnailFactory::kIid, gW.factory[0]);
    gW.resourceFactory.On(3, [](Fake &, const uint32_t *a) { return GiveIf(70, a[2], gW.imageResource); });
    gW.resourceFactory.On(6, [](Fake &, const uint32_t *) { return gW.Truth(70); });
    gW.imageFactory.Reset<kResourceFactory>(209);
    gW.imageFactory.On(4, [](Fake &, const uint32_t *a) { return GiveIf(92, a[2], gW.resource); });

    for (unsigned i = 0; i < 4; ++i) {
        Fake &f = gW.factory[i];
        f.Reset<kFactory>(210 + i);
        f.Returns(3, &gW.resourceFactory);
        f.On(4, [](Fake &, const uint32_t *) { return gW.Truth(85); });
        f.On(5, [](Fake &, const uint32_t *) { return gW.Truth(85); });
        f.On(7, [](Fake &, const uint32_t *a) {
            ++reinterpret_cast<cGZPersistResourceKey *>(uintptr_t(a[0]))->group;
            return 0u;
        });
        // A failed render sometimes leaves a picture behind all the same.
        f.On(8, [](Fake &, const uint32_t *a) {
            const uint32_t answer = gW.Truth(50);
            if (Yes(answer) || gW.script() % 3 == 0) Give(a[5], NextBuffer());
            return answer;
        });
        f.On(9, [](Fake &, const uint32_t *a) {
            const uint32_t answer = gW.Truth(75);
            if (Yes(answer) || gW.script() % 3 == 0) Give(a[3], NextBuffer());
            return answer;
        });
    }
    gW.context.Reset<kContext>(214);
    gW.message.Reset<kMessage>(215);
    gW.messageServer.Reset<kMessageServer>(216);
}

void BuildObjects()
{
    gNames[0] = kModelNames[gW.Chance(60) ? 3 : gW.Below(6)];
    gNames[1] = kModelNames[gW.Below(6)];
    gNames[2] = kPartNames[gW.Below(3)];
    gNames[3] = kPartNames[gW.Below(3)];

    for (Fake *s : {&gW.selector, &gW.master}) {
        s->Reset<kSelector>(s == &gW.selector ? 220 : 221);
        s->Returns(4, gW.Or(gW.definition, 4));
        s->Returns(18, gW.Or(gW.behavior, 4));
        s->Returns(27, gW.Or(gW.master, 6));
        s->Returns(28, gW.Chance(30) ? 0xf51a5e5bu : 1 + gW.Below(3));
        s->Returns(67, gW.Or(gW.fileRef, 4));
        s->Returns(75, &gW.resource);
        s->Returns(76, gW.args());
    }
    gW.definition.Reset<kDefinition>(222);
    for (unsigned i = 0; i < 2; ++i) gW.definition.value[i] = gW.Chance(50) ? 0u : gW.args();
    gW.definition.value[2] = gW.args();
    gW.definition.On(3, [](Fake &self, const uint32_t *a) {
        return a[0] == 0x37 ? self.value[0] : a[0] == 0xcc ? self.value[1] : 0x5e5e0000u;
    });
    gW.definition.On(5, [](Fake &self, const uint32_t *) { return self.value[2]; });
    gW.behavior.Reset<kBehavior>(223);
    gW.behavior.On(39, [](Fake &, const uint32_t *a) {
        const uint32_t answer = gW.Truth(85);
        if (Yes(answer)) reinterpret_cast<cIGZString *>(uintptr_t(a[2]))->FromChar(gNames[0].c_str());
        return answer;
    });
    gW.fileRef.Reset<kFileRef>(224);
    gW.fileRef.Returns(11, gW.Chance(50) ? 0x6f000000u | gW.Below(0x1000000) : gW.args());
    for (unsigned i = 0; i < 2; ++i) {
        gW.material[i].Reset<kMaterial>(225 + i);
        gW.material[i].Returns(3, &gW.materialBase[i]);
        gW.material[i].On(5, [](Fake &, const uint32_t *a) {
            ::new (reinterpret_cast<void *>(uintptr_t(a[0]))) GZString(gNames[1].c_str());
            return a[0];
        });
        gW.material[i].On(6, [](Fake &, const uint32_t *a) {
            ::new (reinterpret_cast<void *>(uintptr_t(a[0]))) GZString(gNames[2].c_str());
            return a[0];
        });
        gW.materialBase[i].Reset<kMaterialBase>(227 + i);
        gW.materialBase[i].Returns(13, gNames[3].c_str());
        gW.override_[i] = gW.Or(gW.material[i], 40);
    }

    Fake *const objects[] = {&gW.object, &gW.mainObject, &gW.simObject};
    for (unsigned i = 0; i < 3; ++i) {
        Fake &o = *objects[i];
        o.Reset<kObject>(230 + i);
        std::memset(gW.objectTable[i], 0, sizeof(gW.objectTable[i]));
        std::memcpy(gW.objectTable[i], o.table, sizeof(o.table));
        gW.objectTable[i][293] = reinterpret_cast<void *>(&MaterialOverrideAt);
        o.vt = gW.objectTable[i];
        static const uint32_t states[] = {0, 1, 7, 0x8000, 0xffff};
        o.Returns(13, gW.Of(states) | gW.Below(3) << 16);
        o.Returns(61, gW.Or(gW.selector, 8));
        o.Returns(104, i == 0 ? gW.Below(2) | gW.Below(3) << 8 : 0u);
    }
    if (gW.Chance(20)) gW.object.AddFace(cITSPerson::kIid, gW.person);
    if (gW.Chance(75)) gW.object.AddFace(cEdithMTObject::kIidEdithMTObjectFace, gW.tile);
    gW.tile.Reset<kTile>(233);
    gW.tile.Returns(6, gW.Or(gW.hostTile, 30));
    gW.hostTile.Reset<kTile>(234);
    gW.hostTile.Returns(11, &gW.mainObject);
    gW.person.Reset<kPerson>(235);
    gW.person.Returns(8, &gW.simObject);
    gW.product.Reset<kProduct>(236);
    gW.product.On(25, [](Fake &, const uint32_t *a) {
        *reinterpret_cast<uint32_t *>(uintptr_t(a[1])) = kGroups[0];
        *reinterpret_cast<uint32_t *>(uintptr_t(a[2])) = 0x77;
        return gW.Truth(80);
    });
    gW.scene.Reset<kUnknown>(237);
    gW.properties.Reset<kUnknown>(238);
}

void BuildNeighborhood()
{
    static const char *const prefixes[] = {"N001", "a neighbourhood prefix that is long", "nowhere"};
    gPrefix = std::make_unique<cRZString>(prefixes[gW.Chance(8) ? 2 : gW.Below(2)]);
    gW.controller.Reset<kController>(240);
    gW.controller.Returns(6, &gW.neighborhood);
    gW.neighborhood.Reset<kNeighborhood>(241);
    gW.neighborhood.Returns(8, gPrefix.get());
    gW.globals.Reset<kGlobals>(242);
    gW.globals.Returns(10, gW.Or(gW.neighbors, 10));
    gW.neighbors.Reset<kNeighbors>(243);
    gW.neighbors.Returns(16, gW.Or(gW.neighbor, 10));
    gW.neighbor.Reset<kNeighbor>(244);
    gW.neighbor.Returns(15, 1 + gW.Below(3));
}

// The service's own +8 vtable: what a slot forwards to.
void BuildFace()
{
    gW.face.Reset<kFace>(250);
    gW.face.On(7, [](Fake &, const uint32_t *a) { return GiveIf(85, a[2], NextBuffer()); });
    for (unsigned slot : {9u, 10u, 11u, 13u, 14u, 15u, 19u, 20u, 22u, 23u, 25u, 26u, 27u, 28u, 30u, 32u, 61u, 62u})
        gW.face.On(slot, [](Fake &, const uint32_t *) { return gW.Truth(50); });
    gW.face.Embed(gW.serviceFace());
}

cGZPersistResourceKey RandomKey()
{
    return {gW.Of(kTypes), gW.Of(kGroups), 1 + gW.Below(3), gW.Below(2) * 5};
}
uint32_t RandomSide()
{
    static const uint32_t sides[] = {64, 128};
    return gW.Of(sides);
}
cTSUIThumbnailCacheKey RandomCacheKey()
{
    return {RandomKey(), RandomSide(), RandomSide(), gW.Chance(50)};
}

void BuildService(difftest::Context &ctx)
{
    std::memset(gW.memory, 0x5e, sizeof(gW.memory));
    ctx.Original<void *(__thiscall *)(void *)>(0x7255c4)(gW.memory);
    Service &s = *gW.service();
    s.mRefCount = 5;
    s.mCachedBytes = gW.Below(1900000);
    s.mMaxCachedBytes = gW.Chance(80) ? 2000000u : 1000000u;
    if (gW.Chance(92)) s.mContext = reinterpret_cast<cITSUIThumbnailFactoryContext *>(&gW.context);
    for (uint32_t n = gW.Below(6); n; --n)
        s.mCache.push_back({RandomCacheKey(), cRZAutoRefCount<cIGZBuffer>(reinterpret_cast<cIGZBuffer *>(&NextBuffer()))});
    for (NeighborhoodThumbnailGroups *groups : {&s.mSimGroups, &s.mFamilyGroups}) {
        groups->emplace("n001", gW.Of(kGroups));
        groups->emplace("A Neighbourhood Prefix That Is Long", gW.Of(kGroups));
    }
    for (const uint32_t number : {3u, 4u}) s.mNeighborhoodImages[number] = reinterpret_cast<cIGZBuffer *>(&gW.kept);
    for (unsigned i = 0; i < 4; ++i)
        if (gW.Chance(85)) s.mFactories[kTypes[i]] = reinterpret_cast<cITSUIThumbnailFactory *>(&gW.factory[i]);
}

// The keys of a segment that pass the filter, in the caller's list. What the filter says of each is compared.
uint32_t ListKeys(Fake &, const uint32_t *a)
{
    auto *const list = reinterpret_cast<cIGZPersistResourceKeyList *>(uintptr_t(a[0]));
    auto *const filter = reinterpret_cast<cIGZPersistResourceKeyFilter *>(uintptr_t(a[1]));
    for (const cGZPersistResourceKey &key : gW.listed) {
        const bool passes = !filter || filter->IsKeyIncluded(&key.type);
        Note("listed", {key.type, key.group, key.instance, key.resource, passes});
        if (passes) list->push_back(key);
    }
    return uint32_t(list->size());
}
uint32_t NoteSegments(Fake &, const uint32_t *a)
{
    const auto *const segments = static_cast<void *const *const *>(reinterpret_cast<const void *>(uintptr_t(a[0])));
    for (void *const *segment = segments[0]; segment != segments[1]; ++segment) Note("segment", Ptr(*segment));
    return 1;
}

// The packages, the neighbourhoods and the files around them.
void BuildPackages()
{
    static const char *const paths[] = {"C:\\Saves\\N001\\N001_Neighborhood.package",
                                        "D:\\Some Other Hood\\pictures.package", "C:\\top.package"};
    gPath = paths[gW.Below(3)];
    gPrefix->AddRef();
    gW.listed.clear();
    for (uint32_t n = gW.Below(6); n; --n)
        gW.listed.push_back({gW.Chance(50) ? Service::kImageType : Service::kFamilyType,
                             gW.Chance(75) ? gW.Of(kGroups) : 0x5e1f0003u, 1 + gW.Below(3), gW.Below(2)});

    gW.manager.On(27, [](Fake &, const uint32_t *) { return gW.Truth(85); });
    gW.persist.On(5, [](Fake &, const uint32_t *a) { return GiveIf(75, a[2], gW.imageResource); });
    gW.persist.Returns(11, gW.Of(kGroups));
    gW.persist.Returns(12, gW.Of(kGroups));
    gW.persist.On(21, [](Fake &, const uint32_t *a) { return GiveIf(75, a[1], gW.package); });
    gW.persist.On(49, &NoteSegments);
    gW.persist.On(50, &NoteSegments);
    for (Fake *s : {&gW.segment, &gW.packageSegment}) {
        if (s == &gW.packageSegment) s->Reset<kSegment>(270);
        s->On(11, [](Fake &, const uint32_t *a) {
            reinterpret_cast<cIGZString *>(uintptr_t(a[0]))->FromChar(gPath.c_str());
            return 0u;
        });
        s->On(19, &ListKeys);
    }
    gW.package.Reset<kFile>(269);
    gW.package.Returns(3, &gW.packageSegment);
    gW.package.Returns(4, gW.Chance(80) ? gW.Of(kGroups) : 0x5e1f0004u);

    Fake *const neighborhoods[] = {&gW.neighborhood, &gW.attached[0], &gW.attached[1]};
    for (unsigned i = 0; i < 3; ++i) {
        Fake &n = *neighborhoods[i];
        if (i) n.Reset<kNeighborhood>(271 + i);
        n.Returns(12, 3 + gW.Below(3));
        n.On(14, [](Fake &, const uint32_t *) { return gW.Truth(35); });
        n.Returns(24, &gW.resource);
    }
    gW.globals.Returns(8, &gW.neighborhoodManager);
    gW.neighborhoodManager.Reset<kNeighborhoodManager>(271);
    gW.neighborhoodManager.Returns(10, gW.Or(gW.attached[0], 30));
    gW.neighborhoodManager.On(12, [](Fake &, const uint32_t *a) {
        auto *const list = reinterpret_cast<ServiceRefVector *>(uintptr_t(a[1]));
        for (uint32_t i = gW.script() % 3; i; --i) list->PushBack(&gW.attached[i - 1]);
        return list->Size();
    });
    gW.framework.Reset<kFrameWork>(260);
    gW.framework.On(5, [](Fake &, const uint32_t *a) { return GiveIf(92, a[2], gW.manager); });

    gW.sent.Reset<kMessage>(274);
    if (gW.Chance(92)) gW.sent.AddFace(cIGZMessage2Standard::kIid, gW.message);
    gW.message.Returns(4, 0x5e5eu); // the message is asked for its type, not this face
    gW.message.On(8, [](Fake &, const uint32_t *) { return gW.Truth(75); });
    gW.message.Returns(9, 3 + gW.Below(3));
    gW.message.On(29, [](Fake &, const uint32_t *a) {
        const uint32_t answer = gW.Truth(88);
        if (Yes(answer)) {
            gPrefix->AddRef();
            *static_cast<cIGZString **>(reinterpret_cast<void *>(uintptr_t(a[1]))) = gPrefix.get();
        }
        return answer;
    });

    gW.importContext.Reset<kImportContext>(266);
    if (gW.Chance(90)) gW.importContext.AddFace(cITSNeighborhoodDataImportExportContext::kIid, gW.neighborhoodContext);
    gW.importContext.On(12, [](Fake &, const uint32_t *a) { return GiveIf(90, a[1], gW.segment); });
    gW.neighborhoodContext.Reset<kNeighborhoodContext>(267);
    gW.neighborhoodContext.Returns(30, &gW.familyContext);
    gW.familyContext.Reset<kFamilyContext>(268);
    gW.familyContext.On(25, [](Fake &, const uint32_t *a) {
        const uint32_t answer = gW.Truth(70);
        if (Yes(answer)) *reinterpret_cast<uint32_t *>(uintptr_t(a[1])) = a[0] + 0x100;
        return answer;
    });
}

// Directories of images, lots, and what writes a picture.
void BuildStores()
{
    gW.directoryFiles.Reset<kDirectoryFiles>(261);
    gW.directoryFiles.Returns(3, &gW.packageSegment);
    gW.directoryFiles.On(4, [](Fake &, const uint32_t *) { return gW.Truth(92); });
    gW.directoryFiles.On(9, [](Fake &, const uint32_t *) { return gW.Truth(90); });
    gW.directoryFiles.Returns(12, gW.Or(gW.extensionMap, 10));
    gW.directoryFiles.On(19, [](Fake &, const uint32_t *a) {
        const uint32_t answer = gW.Truth(60);
        cGZPersistResourceKey key{Service::kImageType, 0x5e1f0003u, 9, 9};
        if (!gW.listed.empty()) key = gW.listed[gW.script() % gW.listed.size()];
        std::memcpy(reinterpret_cast<void *>(uintptr_t(a[2])), &key, sizeof(key));
        return answer;
    });
    gW.extensionMap.Reset<kExtensionMap>(262);
    gW.lot.Reset<kLot>(263);
    gW.lot.value[0] = 1 + gW.Below(6);
    gW.lot.value[1] = 1 + gW.Below(6);
    gW.lot.On(5, [](Fake &self, const uint32_t *a) {
        *reinterpret_cast<uint32_t *>(uintptr_t(a[0])) = self.value[0];
        *reinterpret_cast<uint32_t *>(uintptr_t(a[1])) = self.value[1];
        return a[1];
    });
    gW.stream.Reset<kUnknown>(265);
    gW.writer.Reset<kImageWriter>(264);
    gW.writer.On(19, [](Fake &, const uint32_t *) { return gW.Truth(60); });
    if (gW.Chance(80)) gW.record.AddFace(0xc56b8f08, gW.stream);
    for (Fake *f : {&gW.resourceFactory, &gW.imageFactory}) {
        if (gW.Chance(60)) f->AddFace(cIGZGimexFactory::kIid, gW.writer);
        f->On(4, [](Fake &, const uint32_t *a) { return GiveIf(92, a[2], gW.resource); });
        f->On(6, [](Fake &, const uint32_t *) { return gW.Truth(70); });
    }
}

void Build(difftest::Context &ctx, drawfx::Cells &cells, uint32_t seed, uint32_t options)
{
    gW.args.seed(seed);
    gW.script.seed(seed * 7919 + 1);
    gW.nextBuffer = 0;
    gW.out = nullptr;
    std::memset(gW.flag, 0x5e, sizeof(gW.flag));
    drawfx::AddRange(gW.memory, sizeof(gW.memory), 0x71000000);
    drawfx::AddRange(&gW.out, 4, 0x72000000);
    BuildBuffers();
    BuildFiles();
    BuildObjects();
    BuildNeighborhood();
    gW.kept.Reset<kBuffer>(275);
    gW.kept.AddFace(cIGZBuffer::kIid, gW.kept);
    BuildService(ctx);
    BuildFace();
    const uint32_t missing = options & kNullServices ? 10u : 0u;
    cells.Set(kFrameworkCell, 0u);
    cells.Set(kPersistCell, gW.Or(gW.persist, missing));
    cells.Set(kManagerCell, gW.Or(gW.manager, missing));
    cells.Set(kMessageServerCell, gW.Or(gW.messageServer, missing));
    cells.Set(kControllerCell, gW.Or(gW.controller, 5));
    cells.Set(kGlobalsCell, &gW.globals);
    BuildPackages();
    BuildStores();
    if (options & kWithController) cells.Set(kControllerCell, &gW.controller);
    if (options & kWithFrameWork) cells.Set(kFrameworkCell, &gW.framework);
}

uint32_t TextHash(const std::string &text)
{
    uint32_t hash = 0x811c9dc5;
    for (const char c : text) hash = (hash ^ uint8_t(c)) * 0x01000193;
    return hash;
}

void NoteService()
{
    const Service &s = *gW.service();
    Note("mRefCount", uint32_t(s.mRefCount));
    Note("mContext", Ptr(s.mContext.Get()));
    Note("mCachedBytes", {s.mCachedBytes, s.mMaxCachedBytes});
    for (const cTSUIThumbnailCacheEntry &e : s.mCache)
        Note("cached", {e.mKey.mKey.type, e.mKey.mKey.group, e.mKey.mKey.instance, e.mKey.mKey.resource, e.mKey.mWidth,
                        e.mKey.mHeight, e.mKey.mShrink, Ptr(e.mImage.Get())});
    Note("groups", {uint32_t(s.mSimGroups.size()), uint32_t(s.mFamilyGroups.size()), uint32_t(s.mNeighborhoodImages.size())});
    for (const NeighborhoodThumbnailGroups *groups : {&s.mSimGroups, &s.mFamilyGroups})
        for (const auto &[prefix, group] : *groups) Note("group", {TextHash(prefix.mString), group});
    for (const auto &[number, image] : s.mNeighborhoodImages) Note("image", {number, Ptr(image.Get())});
    Note("own groups", {s.mObjectGroup, s.mProductGroup, s.mRecoloredObjectGroup, s.mDefaultGroup, s.mNeighborhoodObjectGroup});
    std::map<uint32_t, uint32_t> factories;
    for (const auto &[type, factory] : s.mFactories) factories[type] = Ptr(factory.Get());
    for (const auto &[type, factory] : factories) Note("factory", {type, factory});
}

// ---- stand-ins ----

cIGZCOM *__cdecl StandGZCOM() { return reinterpret_cast<cIGZCOM *>(&gW.com); }
uint32_t __cdecl StandScale(cIGZBuffer *source, int32_t width, int32_t height, uint32_t iid, void **out, uint8_t zero)
{
    Note("ScaleBuffer", {Ptr(source), uint32_t(width), uint32_t(height), iid, zero});
    return GiveIf(88, shape::P(out), NextBuffer());
}
uint32_t __cdecl StandResample(cIGZBuffer *target, cIGZBuffer *source, uint8_t zero)
{
    Note("ResampleBuffer", {Ptr(target), Ptr(source), zero});
    return gW.Truth(50);
}
void __fastcall StandAdd(MessageIdSet *self, void *, void *target, void *server)
{
    Note("AddNotifications", {Ptr(self), Ptr(target), Ptr(server)});
}
void __fastcall StandRemove(MessageIdSet *self, void *, void *target, void *server)
{
    Note("RemoveNotifications", {Ptr(self), Ptr(target), Ptr(server)});
}
cRZString *__cdecl StandSprintf(cRZString *self, const char *format, ...)
{
    char text[64];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    self->mString = text;
    return self;
}
// The game's heap is ours, so either side's containers and strings can be freed by the other.
void *__cdecl GameNew(size_t size) { return ::operator new(size); }
void __cdecl GameDelete(void *block, size_t) { ::operator delete(block); }
void __cdecl GameDeleteUnsized(void *block) { ::operator delete(block); }

struct Stands {
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameDeleteUnsized{0x82540fu, shape::CodeOf(&GameDeleteUnsized)};
    shape::StandIn com{0x1ae18d, &GZCOM, &StandGZCOM};
    shape::StandIn scale{0x7444d5, &ui_image::ScaleBuffer, &StandScale};
    shape::StandIn resample{0x74437e, &ui_image::ResampleBuffer, &StandResample};
    shape::StandIn add{0x1c0458, &MessageIdSet::AddNotifications, &StandAdd};
    shape::StandIn remove{0x1c081e, &MessageIdSet::RemoveNotifications, &StandRemove};
    shape::StandIn sprintf{0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf};
};

// ---- running a case ----

template <class... Args> using Method = U(__thiscall *)(void *, Args...);

void NoteResult(uint32_t result)
{
    Note("result", result & 0xff);
    Note("out", Ptr(gW.out));
    uint32_t flags;
    std::memcpy(&flags, gW.flag, 4);
    Note("flag", flags);
}

// `call` gets the function to call (the original, then ours) and notes what it answered.
template <class Fn, class Call>
void Compare(difftest::Context &ctx, const char *name, uint32_t rva, void *ours, uint32_t options, Call call,
             uint32_t seeds = 600)
{
    Stands stands;
    const auto side = [&](Fn fn, uint32_t seed) {
        drawfx::Cells cells;
        return drawfx::Side([&] { Build(ctx, cells, seed, options); },
                            [&] {
                                call(fn);
                                NoteService();
                                ctx.Original<void(__thiscall *)(void *)>(0x725791)(gW.memory);
                                for (const Fake *f : drawfx::gFakes) Note("refs", {f->id, uint32_t(f->refs)});
                                Note("prefix references", uint32_t(gPrefix->mRefCount));
                                gPrefix.reset();
                            });
    };
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        const auto original = side(ctx.Original<Fn>(rva), seed);
        const auto replaced = side(reinterpret_cast<Fn>(ours), seed);
        if (!original.second.empty()) ctx.Fail("%s seed %u: original side: %s", name, seed, original.second[0].c_str());
        if (!drawfx::Same(ctx, original.first, replaced.first, name, seed, replaced.second)) return;
    }
}

void *Face() { return gW.serviceFace(); }
void *Selector() { return gW.Or(gW.selector, 6); }
void *Person() { return gW.Or(gW.person, 6); }
void *Object() { return gW.Or(gW.object, 4); }
void *Material(unsigned i) { return gW.Or(gW.material[i], 45); }
void *Source() { return gW.Or(NextBuffer(), 5); }
uint32_t Guid() { return 1 + gW.Below(3); }
uint32_t State() { return gW.Chance(50) ? 0 : 1 + gW.Below(4); }
uint32_t Iid() { return gW.Chance(85) ? cIGZBuffer::kIid : 0x1234u; }
uint32_t Side() { return gW.Chance(70) ? RandomSide() : gW.Below(500); }

template <class M> void *Code(M member) { return shape::MemberCode(member); }
template <class F> void *Adapter(F function) { return reinterpret_cast<void *>(function); }

} // namespace
