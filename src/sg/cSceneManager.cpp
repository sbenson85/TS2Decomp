// nTSSG::cSceneManager (lanes IR, 261123j). See src/sg/cSceneManager.h.
#include "sg/cSceneManager.h"

#include "game/game.h"
#include "gz/GraphicServices.h"
#include "gz/cDeviceDX.h"
#include "gz/cDeviceResourceManagerDX.h"
#include "gz/cGZEventReflector.h"
#include "gz/cGZRealtimeDebugDisplay.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZString.h"
#include "rz/RZAutoRef.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZStopwatch.h"
#include "sg/DetailObject.h"
#include "sg/SGUtilities.h"
#include "sg/cIDisplayList.h"
#include "sg/cITSCameraControllerManager.h"
#include "ts/cTSCommonSystem.h"
#include "ts/cTSEffectsManager.h"
#include "ts/cTSGlobals.h"

#include <cmath>
#include <new>

namespace {

// Calls of Tick since the statistics were last counted.
uint32_t &sTickCounter = ts2_rva_10d92dc;

using nGZSceneGraph::cICompositionTreeNode;

// The period of slot 23's call counter.
constexpr uint32_t kTickPeriod = 30;

// The classes the scene manager asks the COM director for.
constexpr uint32_t kClsSceneNode = 0x25232b11, kIidSceneNode = 0x516c708;
constexpr uint32_t kClsViewerRefNode = 0xdca76dbb, kIidViewerRefNode = 0x5ca76db6;
constexpr uint32_t kClsExplicitBoundNode = 0x5d3a239c, kIidExplicitBoundNode = 0x7d3a2385;
constexpr uint32_t kClsStatisticsTraversal = 0xfa2e6efa, kIidStatisticsTraversal = 0x7a2e6d6f;
// The common system service (cITSCommonSystem) the camera controller manager comes from.
constexpr uint32_t kCommonSystemService = 0x8af76dc8, kIidCommonSystem = 0x4af76d8c;

// The bound flags of the frame levels (SetFrameFlag).
constexpr uint32_t kBoundFlagBlendIn = 0x20000000, kBoundFlagBlendOut = 0x40000000;

// The counters 0, 1 and 8 are the debug display's kind 0 entries (keyed by their address).
constexpr uint32_t kDisplayedCounters[] = {0, 1, 8};

// The camera controller manager, from the common system service (fetched each time, released at once).
cITSCameraControllerManager *CameraControllers()
{
    ScopedRef common{nullptr};
    if (cIGZFrameWork *framework = RZFramework())
        framework->GetSystemService(kCommonSystemService, kIidCommonSystem, &common.mObject);
    // ORIGINAL-BUG: the service is used without a null check.
    auto *cameras = static_cast<cITSCameraControllerManager *>(
        static_cast<cITSCommonSystem *>(common.mObject)->GetCameraControllerManager());
    common.ReleaseObject();
    return cameras;
}

// A frame's fps from its milliseconds; nothing for (nearly) zero. NaN divides, as the original's `comiss; jb` does.
float FramesPerSecond(float ms)
{
    constexpr float kEpsilon = 0x1.0624dep-33f; // 0xda1a28
    if (!(std::fabs(ms) <= kEpsilon)) return 1000.0f / ms;
    return 0.0f;
}

// UpdateStats' debug-only services. No class in the image answers either: every use of these ids is a request
// (GetSystemService) and no QueryInterface compares them, so in the game both requests fail and their lines stay off.
// The Esper service id is also asked for with this iid by cTSEffectsManager::CreateEffect.
constexpr uint32_t kRenderStatsService = 0x5c585701, kIidRenderStats = 0x5c5856f8;
constexpr uint32_t kEsperService = 0x8d127822, kIidEsperStats = 0x6d1922a7;

// The device resources' interfaces the memory line sorts them by (the first one each answers).
constexpr uint32_t kIidStateBlock = 0xc9714531;
constexpr uint32_t kIidVertexShader = 0x5b840091, kIidPixelShader = 0xcc433302;
constexpr uint32_t kIidTextureFace = 0xe944343d, kIidTextureBase = 0x694312a3;
constexpr uint32_t kIidIndexBuffer = 0xbb813fed;
constexpr uint32_t kIidVertexBufferFace = 0x5b7a96c6, kIidVertexBuffer = 0xfb7a964e;

constexpr float kPerMegabyte = 1.0f / 1048576.0f; // 0xdb562c

// An unsigned count as a float (through a double, as the original converts it).
float U2F(uint32_t value) { return static_cast<float>(static_cast<double>(value)); }

// The Esper statistics service, fetched each time (released by the caller).
ScopedRef EsperStats()
{
    ScopedRef esper{nullptr};
    if (cIGZFrameWork *framework = RZFramework())
        framework->GetSystemService(kEsperService, kIidEsperStats, &esper.mObject);
    return esper;
}

} // namespace

namespace nTSSG {

cSceneManager::StatsGate cSceneManager::sRenderStats = {}, cSceneManager::sTestingCheats = {},
                         cSceneManager::sEsperStats = {};
char cSceneManager::sSpinner = '-';

cSceneManager::cSceneManager()
{
    mSecondWatch.w.Start();
}

cSceneManager::~cSceneManager() noexcept = default;

cSceneManager *__cdecl cSceneManager::Create() { return new cSceneManager; }

cSceneManager *__fastcall cSceneManagerAdapters::Construct(void *memory, void *)
{
    return new (memory) cSceneManager;
}

// ---- cIGZUnknown ----

bool cSceneManager::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != 1 && iid != kIid && iid != kClassId) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cSceneManager::Release()
{
    if (--mRefCount) return mRefCount;
    delete this;
    return 0;
}

// ---- cISceneManager ----

bool cSceneManager::Init()
{
    mFrameWatch.w.Start();
    for (uint64_t &time : mTimes) time = 0;
    if (cIGZRealtimeDebugDisplay *display = GetCachedRealtimeDebugDisplay())
        for (uint32_t counter : kDisplayedCounters)
            display->AddEntry0(&mCounters[counter]);
    cIGZCOM *com = GZCOM();
    com->GetClassObject(kClsStatisticsTraversal, kIidStatisticsTraversal, mStatistics.AsPPVoid());
    return true;
}

bool cSceneManager::Shutdown()
{
    mStatistics.AsPPVoid();
    if (cIGZRealtimeDebugDisplay *display = GetCachedRealtimeDebugDisplay())
        for (uint32_t counter : kDisplayedCounters)
            display->RemoveEntry0(&mCounters[counter]);
    mScene.AsPPVoid();
    mViewer.AsPPVoid();
    CameraControllers()->SetViewer(nullptr);
    return true;
}

void cSceneManager::SetFrameRange(int32_t first, int32_t last)
{
    int32_t oldFirst = FirstFrame();
    const int32_t oldLast = LastFrame();
    if (oldLast < oldFirst || last < oldFirst || oldLast < first) {
        // No overlap: every level replaced.
        const int32_t count = static_cast<int32_t>(mFrames.size());
        for (int32_t i = 0; i < count; ++i) RemoveFrame(true);
        for (int32_t i = 0; i < last - first + 1; ++i) AddFrame(true, first + i);
    } else {
        const int32_t front = first - oldFirst;
        if (front < 0) {
            for (int32_t i = 0; i < -front; ++i) AddFrame(false, --oldFirst);
        } else {
            for (int32_t i = 0; i < front; ++i) RemoveFrame(false);
        }
        const int32_t back = last - oldLast;
        if (back > 0) {
            for (int32_t i = 0; i < back; ++i) AddFrame(true, oldLast + 1 + i);
        } else {
            for (int32_t i = 0; i < -back; ++i) RemoveFrame(true);
        }
    }
    mFirstFrame = first;
}

void cSceneManager::CreateScene(int32_t first, int32_t last)
{
    mScene.AsPPVoid();
    mViewer.AsPPVoid();
    cITSCameraControllerManager *cameras = CameraControllers();
    cameras->SetViewer(nullptr);
    GZCOM()->GetClassObject(kClsSceneNode, kIidSceneNode, mScene.AsPPVoid());
    GZCOM()->GetClassObject(kClsViewerRefNode, kIidViewerRefNode, mViewer.AsPPVoid());
    mViewer->ResizeEntries(1);
    mScene->AddChild(mViewer.Get());
    cameras->SetViewer(mViewer.Get());
    SetFrameRange(first, last);
}

void cSceneManager::AddNode(cICompositionTreeNode *node)
{
    nGZSceneGraph::SetBoundFlagInTree(node, 1, 0, 0, ~0u, ~0u);
    mScene->AddChild(node);
}

void cSceneManager::AddNodeToFrame(cICompositionTreeNode *node, int32_t frame)
{
    const uint8_t flag = FrameFlag(frame);
    nGZSceneGraph::SetBoundFlagInTree(node, flag, 0, 0, ~0u, ~0u);
    Frame(frame).mNode->AddChild(node);
}

void cSceneManager::RemoveNode(cICompositionTreeNode *node) { mScene->RemoveChild(node); }

void cSceneManager::RemoveNodeFromFrame(cICompositionTreeNode *node, int32_t frame)
{
    nGZSceneGraph::SetBoundFlagInTree(node, 1, 0, 0, ~0u, ~0u);
    Frame(frame).mNode->RemoveChild(node);
}

void cSceneManager::AddChildNode(cICompositionTreeNode *parent, cICompositionTreeNode *node)
{
    // The node takes the flag of the nearest ancestor (the parent included) that has flag 1 set: its flag 11.
    for (cICompositionTreeNode *p = parent; p; p = p->GetParent()) {
        if (p->TestFlag(1)) {
            nGZSceneGraph::SetBoundFlagInTree(node, static_cast<uint8_t>(p->TestFlag(11)), 0, 0, ~0u, ~0u);
            break;
        }
    }
    parent->AddChild(node); // ORIGINAL-BUG: a null parent is called through
}

void cSceneManager::SetFrameFlag(int32_t frame, uint32_t flag)
{
    cSceneFrame &level = Frame(frame);
    const uint8_t on = static_cast<uint8_t>(flag);
    level.mFlag = on;
    nGZSceneGraph::SetBoundFlagInTree(level.mNode.Get(), flag, 4, 0, ~0u, ~0u);
    if (frame < LastFrame()) {
        const uint8_t nextFlag = Frame(frame + 1).mFlag;
        const uint32_t next = mBlendFrames && (on || nextFlag);
        SetFrameBoundFlag(frame + 1, next, kBoundFlagBlendIn);
        SetFrameBoundFlag(frame + 1, next, kBoundFlagBlendOut);
    }
    const uint8_t previous = frame >= 1 ? Frame(frame - 1).mFlag : 0;
    SetFrameBoundFlag(frame, mBlendFrames && (on || previous), kBoundFlagBlendIn);
    SetFrameBoundFlag(frame, on || (mBlendFrames && previous), kBoundFlagBlendOut);
}

void cSceneManager::SetFrameBoundFlag(int32_t frame, uint32_t value, uint32_t mask)
{
    nGZSceneGraph::SetBoundFlagInTree(Frame(frame).mNode.Get(), value, 0, 0, mask, ~0u);
}

// Once a frame (the game's frame loop calls slot 15): times the frame, keeps the ring and the sample vector, and writes
// the debug display's lines (counters 1-9, joined into counter 10). Most of the lines are written only when testing cheats
// are on; the render statistics and Esper parts belong to services no class in the image answers.
void cSceneManager::UpdateStats()
{
    cIGZRealtimeDebugDisplay *display = GetCachedRealtimeDebugDisplay();
    const bool displayOn = display && display->IsVisible();
    RZAutoRef render{nullptr};
    if (cIGZFrameWork *framework = RZFramework())
        framework->GetSystemService(kRenderStatsService, kIidRenderStats, &render.mObject);

    // Each gate is read once per run (a thread-safe static each in the original).
    if (!sRenderStats.ready) {
        sRenderStats = {true, render.mObject != nullptr};
    }
    if (!sTestingCheats.ready) {
        // ORIGINAL-BUG: the globals singleton is used without a null check.
        sTestingCheats = {true, TSGlobals()->TestingCheatsEnabled()};
    }
    if (!sEsperStats.ready) {
        ScopedRef esper{nullptr};
        if (cIGZFrameWork *framework = RZFramework())
            framework->GetSystemService(kEsperService, kIidEsperStats, &esper.mObject);
        sEsperStats = {true, esper.mObject != nullptr};
        esper.ReleaseObject();
    }
    const bool renderStats = sRenderStats.on, cheats = sTestingCheats.on, esperStats = sEsperStats.on;
    if (!cheats && !displayOn && !renderStats && !esperStats) {
        render.ReleaseObject();
        return;
    }

    cICustomStatisticsTraversal *counts = renderStats || cheats || esperStats ? Tick() : nullptr;
    // The display list's counters (taken and reset): parts, lights, two cache counts (hits, misses), shader changes,
    // draw calls.
    uint32_t list[6];
    static_cast<nGZSceneGraph::cIDisplayList *>(nGZSceneGraph::GetDetailObject())->TakeStats(list, 1);
    uint32_t vertices = ~0u, primitives = ~0u;
    if (renderStats) {
        auto *stats = static_cast<cIUnidentifiedRenderStats *>(render.mObject);
        const uint32_t parts = stats->GetCounter("RenderedParts");
        const uint32_t lights = stats->GetCounter("RenderedLights");
        const uint32_t shaderChanges = stats->GetCounter("RenderedShaderChanges");
        const uint32_t drawCalls = stats->GetCounter("RenderedDrawCalls");
        vertices = stats->GetCounter("NumVertices");
        primitives = stats->GetCounter("NumPrimitives");
        // ORIGINAL-BUG: the original copies two never-written stack words into the cache counts; ours zeroes them.
        const uint32_t replaced[6] = {parts, lights, 0, 0, shaderChanges, drawCalls};
        for (int i = 0; i < 6; ++i) list[i] = replaced[i];
    }

    // This frame's time, into the ring and (while sampling) the sample vector, a thousand slots at a time.
    float ms;
    mFrameWatch.w.ElapsedAsFloat(&ms);
    mFrameWatch.w.Restart();
    mTimes[mFrameIndex] = static_cast<uint64_t>(static_cast<int64_t>(ms)); // (signed, as the original converts)
    if (mSamplesReset) {
        if (mSampleCount % 1000 == 0) mSamples.resize(static_cast<uint32_t>(mSampleCount) + 1000);
        mSamples[static_cast<uint32_t>(mSampleCount)] = static_cast<uint64_t>(static_cast<int64_t>(ms)); // (signed, as the original converts)
        ++mSampleCount;
    }

    const float average = AverageFrameMs();
    const float least = MinFrameMs();
    const float most = MaxFrameMs();
    float workingSet = 0.0f;
    const float averageFps = FramesPerSecond(average);
    const float frameFps = FramesPerSecond(ms * 0.001f);
    sSpinner = sSpinner == '-' ? '\\' : sSpinner == '\\' ? '/' : '-';
    mCounters[1].s.AsInterface()->Sprintf("FPS: %04.1f %04.1f %c (%.1fms min/max:%.1fms/%.1fms)",
                                          static_cast<double>(frameFps), static_cast<double>(averageFps), sSpinner,
                                          static_cast<double>(average), static_cast<double>(least),
                                          static_cast<double>(most));

    if (cheats) {
        // The getters are called in the original's order (its arguments are evaluated right to left).
        // (each difference's subtrahend first, then its minuend)
        int32_t subtrahend = counts->PeopleDrawn();
        const int32_t objectsDrawn = counts->Drawn() - subtrahend;
        subtrahend = counts->PeopleVisible();
        const int32_t objectsVisible = counts->Visible() - subtrahend;
        subtrahend = counts->People();
        const int32_t objects = counts->Total() - subtrahend;
        const int32_t peopleDrawn = counts->PeopleDrawn();
        const int32_t peopleRendered = counts->PeopleRendered();
        const int32_t peopleVisible = counts->PeopleVisible();
        const int32_t people = counts->People();
        mCounters[2].s.AsInterface()->Sprintf("People %d(v%d/r%d/d%d)/Objects %d(v%d/d%d)", people, peopleVisible,
                                              peopleRendered, peopleDrawn, objects, objectsVisible, objectsDrawn);
        const int32_t parts = counts->Parts();
        const int32_t geoms = counts->Geoms();
        const int32_t shapes = counts->Shapes();
        const int32_t shapeRefs = counts->ShapeRefs();
        mCounters[3].s.AsInterface()->Sprintf("ShapeRefs %d/Shapes %d/Geoms %d/Parts %d/Rendered parts %d", shapeRefs,
                                              shapes, geoms, parts, list[0]);
        mCounters[4].s.AsInterface()->Sprintf("Verts Total %d/Submitted verts %d/Submitted tris %d", counts->Vertices(),
                                              vertices, primitives);
        float hitRate = list[2] ? U2F(list[2]) / U2F(list[2] + list[3]) : 1.0f;
        hitRate *= 100.0f;
        const int32_t lights = counts->Lights();
        const int32_t lightRefs = counts->LightRefs();
        mCounters[5].s.AsInterface()->Sprintf("LightRefs %d/Lights %d/Rendered lights %d/Cache hitrate %.1f",
                                              lightRefs, lights, list[1], static_cast<double>(hitRate));
        mCounters[6].s.AsInterface()->Sprintf("Shader changes %d/Batches %d", list[4], list[5]);

        ScopedRef common{nullptr};
        if (cIGZFrameWork *framework = RZFramework())
            framework->GetSystemService(kCommonSystemService, kIidCommonSystem, &common.mObject);
        // ORIGINAL-BUG: the service is used without a null check.
        cIGZUnknown *effects = static_cast<cITSCommonSystem *>(common.mObject)->GetEffectsManager();
        common.ReleaseObject();
        if (effects) static_cast<cITSEffectsManager *>(effects)->PrintStats(&mCounters[7].s);
    }

    // Every hundred frames (when the ring wraps).
    mFrameIndex = (mFrameIndex + 1) % kFrameCount;
    if (!mFrameIndex) {
        if (esperStats) {
            {
                ScopedRef esper = EsperStats();
                if (esper.mObject) static_cast<cIUnidentifiedEsperStats *>(esper.mObject)->SetAverageFps(averageFps);
                esper.ReleaseObject();
            }
            {
                ScopedRef esper = EsperStats();
                if (esper.mObject)
                    static_cast<cIUnidentifiedEsperStats *>(esper.mObject)
                        ->SetVertexCount(static_cast<float>(counts->Vertices()));
                esper.ReleaseObject();
            }
            {
                ScopedRef esper = EsperStats();
                if (esper.mObject)
                    static_cast<cIUnidentifiedEsperStats *>(esper.mObject)
                        ->SetWorkingSetMegabytes(U2F(mMemoryInfo.WorkingSetBytes()) * kPerMegabyte);
                esper.ReleaseObject();
            }
        }
        if (mStatsSink.Get()) mStatsSink->SetFrameStats(average, averageFps);
    }

    // Once a second: the memory line, and with testing cheats the configuration change manager's line.
    float elapsed = 0.0f;
    mSecondWatch.w.ElapsedAsFloat(&elapsed);
    if (elapsed > 1.0f) {
        mSecondWatch.w.Restart();
        int32_t faults = 0;
        float pagefile = 0.0f, textures = 0.0f, vertexBuffers = 0.0f, indexBuffers = 0.0f, stateBlocks = 0.0f,
              shaders = 0.0f;
        if (mMemoryInfo.Snapshot(nullptr)) {
            workingSet = U2F(mMemoryInfo.WorkingSetBytes()) * kPerMegabyte;
            pagefile = U2F(mMemoryInfo.PagefileBytes()) * kPerMegabyte;
            const uint32_t total = mMemoryInfo.PageFaultCount();
            faults = static_cast<int32_t>(total - mLastPageFaults);
            mLastPageFaults = total;
        }
        if (nGZGraphic4::cIDeviceDX *device = nGZGraphic4::GetCurrentDeviceCached()) {
            nGZGraphic4::cIDeviceResourceManager *manager = device->GetResourceManager();
            const nGZGraphic4::cDeviceResourceRange range = manager->GetResources();
            while (!range.mCurrent->IsEqual(range.mEnd)) {
                {
                    // Each kind of resource asked for by its interfaces (the holders in the original's order), the
                    // interface found released before the cursor steps.
                    cRZAutoRefCount<cIGZUnknown> textureFace, texture, vertexBuffer, vertexBufferFace, indexBuffer,
                        stateBlock, vertexShader, pixelShader;
                    float *bucket = nullptr;
                    if (range.mCurrent->Get()->QueryInterface(kIidStateBlock, stateBlock.AsPPVoid()))
                        bucket = &stateBlocks;
                    else if (range.mCurrent->Get()->QueryInterface(kIidVertexShader, vertexShader.AsPPVoid()) ||
                             range.mCurrent->Get()->QueryInterface(kIidPixelShader, pixelShader.AsPPVoid()))
                        bucket = &shaders;
                    else if (range.mCurrent->Get()->QueryInterface(kIidTextureFace, textureFace.AsPPVoid()) ||
                             range.mCurrent->Get()->QueryInterface(kIidTextureBase, texture.AsPPVoid()))
                        bucket = &textures;
                    else if (range.mCurrent->Get()->QueryInterface(kIidIndexBuffer, indexBuffer.AsPPVoid()))
                        bucket = &indexBuffers;
                    else if (range.mCurrent->Get()->QueryInterface(kIidVertexBufferFace,
                                                                   vertexBufferFace.AsPPVoid()) ||
                             range.mCurrent->Get()->QueryInterface(kIidVertexBuffer, vertexBuffer.AsPPVoid()))
                        bucket = &vertexBuffers;
                    if (bucket) *bucket = U2F(range.mCurrent->Get()->GetMemorySize()) + *bucket;
                }
                range.mCurrent->Next();
            }
            nGZEvent::ReleaseIteratorRange(reinterpret_cast<cIGZUnknown *const *>(&range));
            textures *= kPerMegabyte;
            vertexBuffers *= kPerMegabyte;
            indexBuffers *= kPerMegabyte;
            stateBlocks *= kPerMegabyte;
            shaders *= kPerMegabyte;
        }
        mCounters[8].s.AsInterface()->Sprintf(
            "VM: %04.1f WS: %04.1f PF: %05d Tex: %03.1f VB: %03.1f IB: %03.1f SB: %03.1f Shdr: %03.1f",
            static_cast<double>(pagefile), static_cast<double>(workingSet), faults, static_cast<double>(textures),
            static_cast<double>(vertexBuffers), static_cast<double>(indexBuffers), static_cast<double>(stateBlocks),
            static_cast<double>(shaders));
        if (cheats) {
            if (cITSGlobals *globals = TSGlobals()) {
                if (void *changes = globals->GetConfigurationChangeManager())
                    static_cast<cITSConfigurationChangeManager *>(changes)->PrintStatus(mCounters[9].s.AsInterface());
            }
        }
    }

    // Counter 10: lines 1-9, each followed by a newline.
    {
        SceneManagerString newline("\n");
        mCounters[10].s.mString.clear();
        cIGZString *all = mCounters[10].s.AsInterface();
        for (int i = 1; i <= 9; ++i) {
            all->Append(*mCounters[i].s.AsInterface());
            all->Append(*newline.s.AsInterface());
        }
    }
    render.ReleaseObject();
}

int32_t cSceneManager::LastFrame() { return static_cast<int32_t>(mFrames.size()) - 1 + mFirstFrame; }

nGZSceneGraph::cIExplicitBoundNode *cSceneManager::FrameNode(int32_t frame) { return Frame(frame).mNode.Get(); }

uint8_t cSceneManager::FrameFlag(int32_t frame) { return Frame(frame).mFlag; }

cICustomStatisticsTraversal *cSceneManager::Tick()
{
    if (!sTickCounter) mStatistics->Count(mScene.Get());
    sTickCounter = (sTickCounter + 1) % kTickPeriod;
    return mStatistics.Get();
}

const char *cSceneManager::FpsLine() { return mCounters[1].s.AsInterface()->ToChar(); }

const char *cSceneManager::AllLines() { return mCounters[10].s.AsInterface()->ToChar(); }

void cSceneManager::ResetSamples()
{
    mSamplesReset = 1;
    mSamples.resize(0);
    mSampleCount = 0;
}

void cSceneManager::PrintFrameStats(cIGZString *out)
{
    if (!mSamplesReset) return;
    mSamplesReset = 0;
    uint64_t sum = 0, least = UINT64_MAX, most = 0;
    for (int32_t i = 0; static_cast<uint64_t>(static_cast<int64_t>(i)) < mSampleCount; ++i) {
        const uint64_t sample = mSamples[i];
        if (sample < least) least = sample;
        if (sample > most) most = sample;
        sum += sample;
    }
    const float average =
        static_cast<float>(static_cast<double>(static_cast<int64_t>(sum)) / static_cast<double>(mSampleCount * 1000));
    const float leastMs = static_cast<float>(static_cast<double>(static_cast<int64_t>(least)) / 1000.0);
    const float mostMs = static_cast<float>(static_cast<double>(static_cast<int64_t>(most)) / 1000.0);
    out->Sprintf("FPS: avg(%04.1f) min/max(%04.1f/%04.1f) MSPF: avg(%.1f) min/max:(%.1fms/%.1fms)\n",
                 static_cast<double>(FramesPerSecond(average)), static_cast<double>(FramesPerSecond(mostMs)),
                 static_cast<double>(FramesPerSecond(leastMs)), static_cast<double>(average),
                 static_cast<double>(leastMs), static_cast<double>(mostMs));
}

float cSceneManager::AverageFrameMs()
{
    uint64_t sum = 0;
    for (uint64_t time : mTimes) sum += time;
    return static_cast<float>(static_cast<double>(static_cast<int64_t>(sum)) / 100000.0);
}

float cSceneManager::MinFrameMs()
{
    uint64_t least = UINT64_MAX;
    for (uint64_t time : mTimes)
        if (time < least) least = time;
    return static_cast<float>(static_cast<double>(static_cast<int64_t>(least)) / 1000.0);
}

float cSceneManager::MaxFrameMs()
{
    uint64_t most = 0;
    for (uint64_t time : mTimes)
        if (time > most) most = time;
    return static_cast<float>(static_cast<double>(static_cast<int64_t>(most)) / 1000.0);
}

void cSceneManager::AddFrame(bool back, int32_t number)
{
    cRZAutoRefCount<nGZSceneGraph::cIExplicitBoundNode> node;
    GZCOM()->GetClassObject(kClsExplicitBoundNode, kIidExplicitBoundNode, node.AsPPVoid());
    SceneManagerString tag;
    tag.s.Sprintf("level%08x", number);
    nGZSceneGraph::SetNodeTag(node.Get(), tag.s.ToChar());
    mScene->AddChild(node.Get());
    cSceneFrame level{node, 1};
    if (back)
        mFrames.push_back(level);
    else
        mFrames.push_front(level);
}

void cSceneManager::RemoveFrame(bool back)
{
    cSceneFrame level = back ? mFrames.back() : mFrames.front();
    mScene->RemoveChild(level.mNode.Get());
    if (back)
        mFrames.pop_back();
    else
        mFrames.pop_front();
}

} // namespace nTSSG
