// anim_eval: the animation subsystem's standalone program (docs/roadmap.md; docs/subsystems/animation.md, "Lane
// 261215x"). Opens a .package through our packed-file segment, reads its animation resources (type 0xfb00791e) with our
// cGZPersistBinaryReader into our cAnimResourceConst, evaluates every channel at five times of the animation, and
// prints per resource the canonical summary line (`summary ...`, standalone/anim_eval_summary.h) the acceptance
// difftest computes for the original.
//
//   anim_eval <file.package> [instance-hex [group-hex [resource-hex]]]   the first resource whose key matches, in detail
//   anim_eval <file.package> --index N                                   resource N of the package's list, in detail
//   anim_eval <file.package> --all | --limit N                           every resource (the first N): a line each, totals
//
// Built from our sources with no game image, as gmdc_decode is: CMakeLists.txt's gate (tools/noimage.py --check) keeps
// the exe only when no live code reaches an image address.
//
// The path is the game's: the segment's key list through a type filter, OpenRecord, the record's cIGZIStream wrapped in
// a cIStreamStringBehaviourAdaptor, and the reader's ReadRoot, as the scene-graph factory's Read (0xa4d750) does. What
// the game's start-up provides for it (the framework, its services and the class factories) StandUp provides here.
#include "anim_eval_summary.h"

#include "gz/cGZDBSegmentPackedFile.h"
#include "gz/cGZPersistBinaryReader.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZDBPFIndex.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistResourceKeyFilter.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "gz/cIStreamStringBehaviourAdaptor.h"
#include "rz/RZCOMDllDirectorShape.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "sg/cChannelStrategy.h"
#include "sg/cChannelStrategyQ.h"
#include "sg/cIKStrategy.h"
#include "sg/cSceneGraphSystem.h"
#include "sg/cStringPool.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace {

using namespace nGZSceneDBAnim;
using nGZSceneGraph::cISGResource;

constexpr uint32_t kIStreamIid = 0x051b11bd; // cIGZIStream, asked of an opened record

// Which keys the segment lists: the animations, narrowed by the command line's key. A member of Options: not counted.
class KeyFilter final : public cIGZPersistResourceKeyFilter {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool IsKeyIncluded(const uint32_t *words) override
    {
        const auto &key = *reinterpret_cast<const cGZPersistResourceKey *>(words);
        return key.type == cAnimResourceConst::kTypeId && (mFields < 1 || key.instance == mInstance) &&
               (mFields < 2 || key.group == mGroup) && (mFields < 3 || key.resource == mResource);
    }

    int mFields = 0; // how many of instance, group, resource must match
    uint32_t mInstance = 0, mGroup = 0, mResource = 0;
};

// ---- The start-up's objects. Each answers what the path asks; a call nobody expected ends the program.

[[noreturn]] void Unexpected(const char *what)
{
    std::fprintf(stderr, "anim_eval: an unexpected call: %s\n", what);
    std::abort();
}

// The scene-graph system, asked for the string pool a resource's name is interned in.
class SceneGraph final : public nGZSceneGraph::cISceneGraphSystem {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    nGZSceneGraph::cSceneNodeRange GetSceneNodes() override { Unexpected("GetSceneNodes"); }
    nGZSceneGraph::cISceneGraphFactory *GetFactory() override { Unexpected("GetFactory"); }
    nGZSceneGraph::cMaterialManager *GetMaterialManager() override { Unexpected("GetMaterialManager"); }
    nGZSceneGraph::cTextureManager *GetTextureManager() override { Unexpected("GetTextureManager"); }
    nGZSceneGraph::cIRenderGroupManager *GetRenderGroups() override { Unexpected("GetRenderGroups"); }
    nGZSceneGraph::cStringPool *GetStringPool() override { return nGZSceneGraph::cStringPool::Instance(); }
    nGZSceneGraph::cIDisplayList *GetDisplayList() override { Unexpected("GetDisplayList"); }
    nGZCommandParser::cIFileParser *GetFileParser() override { Unexpected("GetFileParser"); }
    nGZSceneGraph::cIMaterialParser *GetMaterialParser() override { Unexpected("GetMaterialParser"); }
    nGZSceneGraph::cILODLevelsStore *GetLODLevels() override { Unexpected("GetLODLevels"); }
};

// The COM registry: the root director's classes.
class ComRegistry final : public cIGZCOM {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t GetClassObject(uint32_t classId, uint32_t iid, void **ppv) override
    {
        return GetCOMDirector()->GetClassObject(classId, iid, ppv);
    }
    cIGZFrameWork *FrameWork() override { Unexpected("FrameWork"); }
    bool AddLibrary(const cIGZString &) override { Unexpected("AddLibrary"); }
    void FreeUnusedLibraries() override { Unexpected("FreeUnusedLibraries"); }
    bool CreateGuid(uint32_t *) override { Unexpected("CreateGuid"); }
    bool CreateGuids(uint32_t *, uint32_t) override { Unexpected("CreateGuids"); }
    bool RealInit() override { Unexpected("RealInit"); }
    void RealShutdown() override { Unexpected("RealShutdown"); }
    void SetServiceRunning(bool) override { Unexpected("SetServiceRunning"); }
    uint32_t EnumerateLibraries(LibraryCallback, void *) override { Unexpected("EnumerateLibraries"); }
    uint32_t EnumerateLibrariesToArray(void **, uint32_t *) override { Unexpected("EnumerateLibrariesToArray"); }
};

// The framework: two system services (the resource manager ReadRoot asks for, and the scene-graph system) and the COM
// registry the root director takes when it is built.
class Framework final : public cIGZFrameWork {
public:
    // The framework holds a reference to its manager, as the game's service registry does, so that a caller's balanced
    // query and release never deletes the member.
    Framework() { mManager.AddRef(); }

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool AddSystemService(cIGZSystemService *) override { Unexpected("AddSystemService"); }
    bool RemoveSystemService(cIGZSystemService *) override { Unexpected("RemoveSystemService"); }
    bool GetSystemService(uint32_t serviceId, uint32_t iid, void **ppv) override
    {
        if (serviceId == cGZPersistResourceManager::kServiceId) return mManager.QueryInterface(iid, ppv);
        if (serviceId != nGZSceneGraph::cSceneGraphSystem::kServiceId || iid != SceneGraph::kIid) return false;
        *ppv = static_cast<nGZSceneGraph::cISceneGraphSystem *>(&mSceneGraph);
        return true;
    }
    bool EnumSystemServices(cIGZUnknownEnumerator *, uint32_t, uint32_t) override { Unexpected("EnumSystemServices"); }
    bool AddHook(cIGZFrameWorkHooks *) override { Unexpected("AddHook"); }
    bool RemoveHook(cIGZFrameWorkHooks *) override { Unexpected("RemoveHook"); }
    bool AddToTick(cIGZSystemService *) override { Unexpected("AddToTick"); }
    bool RemoveFromTick(cIGZSystemService *) override { Unexpected("RemoveFromTick"); }
    bool AddToOnIdle(cIGZSystemService *) override { Unexpected("AddToOnIdle"); }
    bool RemoveFromOnIdle(cIGZSystemService *) override { Unexpected("RemoveFromOnIdle"); }
    uint32_t GetOnIdleInterval() override { Unexpected("GetOnIdleInterval"); }
    void SetOnIdleInterval(int32_t) override { Unexpected("SetOnIdleInterval"); }
    void OnTick(uint32_t) override { Unexpected("OnTick"); }
    void OnIdle() override { Unexpected("OnIdle"); }
    uint8_t IsTickEnabled() override { Unexpected("IsTickEnabled"); }
    void ToggleTick(uint32_t) override { Unexpected("ToggleTick"); }
    void Quit(int32_t) override { Unexpected("Quit"); }
    void AbortiveQuit(int32_t) override { Unexpected("AbortiveQuit"); }
    cIGZCmdLine *CommandLine() override { Unexpected("CommandLine"); }
    uint8_t IsInstall() override { Unexpected("IsInstall"); }
    cIGZCOM *GetCOMObject() override { return &mCom; }
    uint32_t GetState() override { Unexpected("GetState"); }
    void *GetDebugStream() override { Unexpected("GetDebugStream"); }
    void *DefaultDebugStream() override { Unexpected("DefaultDebugStream"); }
    void *DebugStream() override { Unexpected("DebugStream"); }
    void SetDebugStream(void *) override { Unexpected("SetDebugStream"); }
    bool SetDebugLevel(int32_t) override { Unexpected("SetDebugLevel"); }
    int32_t GetDebugLevel() override { Unexpected("GetDebugLevel"); }
    void *StdOut() override { Unexpected("StdOut"); }
    void *StdErr() override { Unexpected("StdErr"); }
    void *StdIn() override { Unexpected("StdIn"); }
    bool GetStream(uint32_t, uint32_t, void **) override { Unexpected("GetStream"); }
    bool SetStream(uint32_t, void *) override { Unexpected("SetStream"); }
    void SetApplication(cIGZApp *) override { Unexpected("SetApplication"); }
    cIGZApp *Application() override { Unexpected("Application"); }
    void ReportException(const char *) override { Unexpected("ReportException"); }
    void *ExceptionNotificationObj() override { Unexpected("ExceptionNotificationObj"); }

private:
    cGZPersistResourceManager mManager;
    SceneGraph mSceneGraph;
    ComRegistry mCom;
};

template <class Class, class Factory> void Register(Factory *factory)
{
    GetCOMDirector()->AddCls(Class::kClassId, reinterpret_cast<void *>(factory));
}

// The framework in its globals, the string pool opened, and the classes decoding and evaluation create: the IK
// chains' strategies (made per chain by the resource's Read) and the channel types' (one object each).
void StandUp()
{
    static Framework framework;
    GlobalFrameworkFace() = UnidentifiedFrameworkReference() = static_cast<cIGZFrameWork *>(&framework);
    nGZSceneGraph::cStringPool::Instance()->Init();

    Register<cIKStrategy7DOF>(&cIKStrategy7DOF::Create);
    Register<cIKStrategyLookAt>(&cIKStrategyLookAt::Create);
    Register<cIKStrategyLookAtDog>(&cIKStrategyLookAtDog::Create);
    Register<cChannelStrategy>(&cChannelStrategy::InstanceUnknown);
    Register<cChannelStrategyXYZ>(&cChannelStrategyXYZ::InstanceUnknown);
    Register<cChannelStrategyQ>(&cChannelStrategyQ::InstanceUnknown);
}

// ---- Reading and printing one resource.

// A new resource read from the record as the scene-graph factory reads one; null when the record gives no stream.
cIAnimResourceConst *ReadResource(cIGZPersistDBRecord &record)
{
    void *answer = nullptr;
    if (!record.QueryInterface(kIStreamIid, &answer) || answer == nullptr) return nullptr;
    auto *const stream = static_cast<cIGZIStream *>(answer);

    auto *const resource = static_cast<cISGResource *>(cAnimResourceConst::Create());
    answer = nullptr;
    resource->QueryInterface(cAnimResourceConst::kIid, &answer);
    auto *const anim = static_cast<cIAnimResourceConst *>(answer); // the caller's reference

    auto *const adaptor = new cIStreamStringBehaviourAdaptor(stream);
    adaptor->AddRef();
    answer = nullptr;
    record.QueryChild(cIGZPersistDBSegment::kIID, &answer);
    auto *const context = static_cast<cIGZUnknown *>(answer); // the segment, as the factory passes it
    cGZPersistBinaryReader reader;
    reader.mRefCount = 1; // a local: balanced counting must not delete it
    reader.ReadRoot(resource, adaptor, context);
    if (context != nullptr) context->Release();
    adaptor->Release();
    stream->Release();
    return anim;
}

const char *TextOr(const char *text, const char *otherwise) { return text != nullptr ? text : otherwise; }

// Every target, chain and channel, and each channel's composed value at the sample times.
void PrintDetails(cIAnimResourceConst &anim, cIChannelData &data)
{
    std::printf("\"%s\": length %g, %u targets, %u event keys\n", TextOr(anim.NameText(), ""), anim.Length(),
                unsigned(anim.TargetCount()),
                unsigned(static_cast<cIEventChannel *>(anim.EventChannelConst())->Count()));
    for (uint32_t t = 0; t < anim.TargetCount(); ++t) {
        cIAnimTarget &target = *animsum::TargetAt(anim, t);
        std::printf("  target %u \"%s\" kind 0x%x: %u channels, %u IK chains\n", unsigned(t),
                    TextOr(target.NameText(), ""), unsigned(target.Kind()), unsigned(target.ChannelsCount()),
                    unsigned(target.ChainsCount()));
        for (uint32_t c = 0; c < target.ChainsCount(); ++c) {
            cIIKChain &chain = *target.ChainsAtConst(c);
            // Shipped chains hold their names' CRCs only (IKRecordName).
            std::printf("    chain %u name 0x%08x third name 0x%08x: %u targets\n", unsigned(c),
                        unsigned(chain.GetNameCrc()), unsigned(chain.GetName3Crc()), unsigned(chain.GetTargetCount()));
        }
        for (uint32_t c = 0; c < target.ChannelsCount(); ++c) {
            cISharedChannel &channel = *target.ChannelsAtConst(c);
            std::printf("    channel %u \"%s\" type 0x%08x:", unsigned(c), TextOr(channel.GetName(), ""),
                        unsigned(channel.ChannelTypeId()));
            int32_t ids[animsum::kMaxKeyChannels] = {};
            for (float fraction : animsum::kSampleFractions) {
                bool done = false;
                std::printf(" (");
                for (float value : animsum::Compose(channel, data, fraction * anim.Length(), ids, &done))
                    std::printf(" %g", value);
                std::printf(" )%s", done ? "" : "!");
            }
            std::printf("\n");
        }
    }
}

bool Evaluate(cIGZPersistDBSegment &segment, const cGZPersistResourceKey &key, bool details, animsum::Totals *totals)
{
    cIGZPersistDBRecord *record = nullptr;
    if (!segment.OpenRecord(key, &record, 1) || record == nullptr) return false;
    cIAnimResourceConst *const anim = ReadResource(*record);
    segment.CloseRecord(record);
    if (anim == nullptr) return false;

    void *answer = nullptr;
    cChannelData::Create()->QueryInterface(cIChannelData::kIid, &answer);
    auto *const data = static_cast<cIChannelData *>(answer);
    if (details) PrintDetails(*anim, *data);
    const animsum::Summary summary = animsum::Summarize(*anim, *data);
    std::printf("group 0x%08x instance 0x%08x resource 0x%08x summary %s\n", unsigned(key.group),
                unsigned(key.instance), unsigned(key.resource), summary.Line().c_str());
    totals->Add(summary);
    data->Release();
    anim->Release();
    return true;
}

// The command line: which resources, and whether to print their details.
struct Options {
    KeyFilter filter;
    uint32_t first = 0, limit = 1;
    bool details = true;

    bool Parse(int argc, char **argv)
    {
        uint32_t *const fields[] = {&filter.mInstance, &filter.mGroup, &filter.mResource};
        for (int i = 2; i < argc; ++i) {
            const std::string option = argv[i];
            const bool hasValue = i + 1 < argc;
            if (option == "--all") {
                limit = UINT32_MAX;
                details = false;
            } else if (option == "--limit" && hasValue) {
                limit = uint32_t(std::strtoul(argv[++i], nullptr, 10));
                details = false;
            } else if (option == "--index" && hasValue) {
                first = uint32_t(std::strtoul(argv[++i], nullptr, 10));
            } else if (option[0] != '-' && filter.mFields < 3) {
                *fields[filter.mFields++] = uint32_t(std::strtoul(option.c_str(), nullptr, 16));
            } else {
                return false;
            }
        }
        return argc >= 2;
    }
};

} // namespace

int main(int argc, char **argv)
{
    Options options;
    if (!options.Parse(argc, argv)) {
        std::fprintf(stderr, "usage: anim_eval <file.package> [instance-hex [group-hex [resource-hex]]]\n"
                             "       anim_eval <file.package> --index N | --all | --limit N\n");
        return 2;
    }

    // Our reference, as the game's resource manager holds one on every segment it opens: closing a record releases the
    // segment it holds as its child.
    auto *const file = new cGZDBSegmentPackedFile;
    file->AddRef();
    cIGZPersistDBSegment &segment = *static_cast<cGZPersistDBSegment *>(file);
    if (!segment.Init() || !segment.SetPath(cRZString(argv[1])) || !segment.Open(true, false)) {
        std::fprintf(stderr, "cannot open %s\n", argv[1]);
        return 1;
    }
    cIGZPersistResourceKeyList keys;
    segment.GetResourceKeyList(&keys, &options.filter);
    std::printf("%u animation resources\n", unsigned(keys.size()));

    StandUp();
    animsum::Totals totals;
    for (size_t i = options.first; i < keys.size() && i - options.first < options.limit; ++i) {
        if (Evaluate(segment, keys[i], options.details, &totals)) continue;
        ++totals.failed;
        std::fprintf(stderr, "cannot read instance 0x%08x\n", unsigned(keys[i].instance));
    }
    if (!options.details) std::printf("%s\n", totals.Line().c_str());

    segment.Close();
    file->Release(); // the last reference: the segment deletes itself
    return totals.resources != 0 && totals.failed == 0 ? 0 : 1;
}
