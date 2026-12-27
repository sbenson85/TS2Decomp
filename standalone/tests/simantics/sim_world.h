#pragma once
// The world the primitives run in: the lot of sim_objects.h, trees kept in memory, and the services the interpreter asks
// for. Trees run through the engine's own interpreter, handlers and operand reader.
#include "sim_objects.h"

#include "rz/ServiceGetters.h"
#include "ts/cTSFamilyRelationship.h"
#include "ts/cTSFamilyRelationshipArray.h"

#include <array>

// Caches of the services this world stands in for.
TS2_OWNED_STATIC(void *, 10cc290); // GetCachedSingletonC
TS2_OWNED_STATIC(void *, 10f51b4); // GetCachedSoundProbe
TS2_OWNED_STATIC(void *, 10f51a8); // the string tables' resource manager
TS2_OWNED_STATIC(void *, 10f51c8); // the language service

namespace golden {

// `Count` slots nobody should call, after those of Base.
template <class Base, int Count> struct RefusedSlots : RefusedSlots<Base, Count - 1> {
    virtual void Refused(RefusedSlots *) { Unexpected("a slot of a world service"); }
};
template <class Base> struct RefusedSlots<Base, 0> : Base {};

// The simulator: its tick flags, words, run state and the household's money.
struct SimulatorSlots14 : RefusedSlots<cIGZUnknown, 11> {
    virtual uint8_t GetTickFlags() = 0;           // slot 14
    virtual int16_t GetWord(uint32_t index) = 0;  // slot 15
    virtual void SetWord(uint32_t, int32_t) = 0;  // slot 16
    virtual int16_t *GetWordAt(uint32_t index) = 0; // slot 17
};
struct SimulatorSlots22 : RefusedSlots<SimulatorSlots14, 4> {
    virtual uint32_t GetRunState() = 0;           // slot 22
    virtual void SetRunState(uint32_t state) = 0; // slot 23
};
struct SimulatorSlots27 : RefusedSlots<SimulatorSlots22, 3> {
    virtual uint32_t GetHaltRequest() = 0; // slot 27
};
struct SimulatorSlots29 : RefusedSlots<SimulatorSlots27, 1> {
    virtual int32_t GetActiveFamilyFunds() = 0; // slot 29
};
struct SimulatorSlots44 : RefusedSlots<SimulatorSlots29, 14> {
    virtual void AdjustActiveFamilyFunds(uint32_t account, int32_t spent) = 0; // slot 44
};
class SimSimulator final : public SimulatorSlots44 {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint8_t GetTickFlags() override { return mTickFlags; }
    int16_t GetWord(uint32_t index) override { return mWords.at(index); }
    void SetWord(uint32_t index, int32_t value) override { mWords.at(index) = static_cast<int16_t>(value); }
    int16_t *GetWordAt(uint32_t index) override { return &mWords.at(index); }
    uint32_t GetRunState() override { return mRunState; }
    void SetRunState(uint32_t state) override { mRunState = state; }
    uint32_t GetHaltRequest() override { return 0; }
    int32_t GetActiveFamilyFunds() override { return mFunds; }
    void AdjustActiveFamilyFunds(uint32_t account, int32_t spent) override
    {
        mFunds -= spent;
        mAccounts[account] += spent;
    }

    uint8_t mTickFlags = 2; // the lot is live: idling counts down
    std::array<int16_t, 60> mWords{};
    uint32_t mRunState = 0;
    int32_t mFunds = 0;
    std::map<uint32_t, int32_t> mAccounts; // what was spent, by account
};

// The simulation's system service (cTSSimSystem.h gives its slots): the trees and tables of the objects, and chance.
struct SimSystemSlots18 : RefusedSlots<cIGZUnknown, 15> {
    virtual bool IsFlagADActive() = 0; // slot 18: whether an error cancels the object's action
};
struct SimSystemSlots55 : RefusedSlots<SimSystemSlots18, 36> {
    virtual cRZRandom *GetRandom() = 0;                      // slot 55
    virtual uint32_t GetBaseIdForKind(uint32_t kind) = 0;    // slot 56
};
struct SimSystemSlots61 : RefusedSlots<SimSystemSlots55, 4> {
    virtual uint32_t GetKindForId(uint32_t treeId) = 0; // slot 61
};
struct SimSystemSlots71 : RefusedSlots<SimSystemSlots61, 9> {
    // Slot 71: the resource of a table or tree of `behavior`.
    virtual bool GetObjectResource(cTSBehavior *behavior, uint32_t type, uint32_t instance, uint32_t iid, void **out) = 0;
    virtual bool GetCachedResource(const cGZPersistResourceKey *key, uint32_t iid, void **out) = 0; // slot 72
};
class SimSystem final : public SimSystemSlots71 {
public:
    static constexpr uint32_t kServiceId = 0xdae3783f, kIid = 0xdae3783e;

    bool QueryInterface(uint32_t, void **out) override
    {
        *out = this;
        return true;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool IsFlagADActive() override { return false; }
    cRZRandom *GetRandom() override { return &mRandom; }
    // Trees and tables: private ones from 0x1000, semi-global ones from 0x2000, global ones from 0x100.
    uint32_t GetBaseIdForKind(uint32_t kind) override { return kind == 2 ? 0x1000 : kind == 3 ? 0x2000 : 0x100; }
    uint32_t GetKindForId(uint32_t id) override { return id < 0x100 ? 0 : id < 0x1000 ? 1 : id < 0x2000 ? 2 : 3; }
    bool GetObjectResource(cTSBehavior *, uint32_t type, uint32_t instance, uint32_t iid, void **out) override
    {
        const auto found = mResources.find({type, instance & 0xffff});
        return found != mResources.end() && found->second->QueryInterface(iid, out);
    }
    bool GetCachedResource(const cGZPersistResourceKey *key, uint32_t iid, void **out) override
    {
        const auto found = mTrees.find(key->instance & 0xffff);
        return key->type == bhavrun::kTypeBhav && found != mTrees.end() && found->second->QueryInterface(iid, out);
    }

    cRZRandom mRandom;
    std::map<uint32_t, TreePointer> mTrees;
    std::map<std::pair<uint32_t, uint32_t>, Counted<cIGZUnknown>> mResources;
};

class SimFramework final : public cIGZFrameWork {
public:
    explicit SimFramework(cTSGlobals &globals, SimSystem &system) : mGlobals(globals), mSystem(system) {}

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    cIGZCOM *GetCOMObject() override { return &gModelCom; }
    bool GetSystemService(uint32_t service, uint32_t iid, void **out) override
    {
        if (service == cTSGlobals::kServiceId) return mGlobals.QueryInterface(iid, out);
        if (service == SimSystem::kServiceId) return mSystem.QueryInterface(iid, out);
        if (service == kStringsService) *out = mStrings;
        else if (service == kLanguageService) *out = mLanguageService;
        else return false;
        return *out != nullptr;
    }

    bool AddSystemService(cIGZSystemService *) override { Unexpected("AddSystemService"); }
    bool RemoveSystemService(cIGZSystemService *) override { Unexpected("RemoveSystemService"); }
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

    static constexpr uint32_t kStringsService = kPersistResourceManagerService, kLanguageService = 0x441e5070;
    // Of edith_world.h; without them there are no texts.
    void *mStrings = nullptr;         // the resource manager the string tables come from
    void *mLanguageService = nullptr; // says which language the texts are in

private:
    cTSGlobals &mGlobals;
    SimSystem &mSystem;
};

class SimWorld {
public:
    SimWorld() : mFramework(mGlobals, mSystem)
    {
        mGlobals.AddRef();
        GlobalFrameworkFace() = UnidentifiedFrameworkReference() = static_cast<cIGZFrameWork *>(&mFramework);
        mGlobals.SetSimulator(&mSimulator);
        mGlobals.SetObjectTable(&mObjectTable);
        mGlobals.SetObjectDefTable(&mDefinitions);
        mGlobals.SetNeighborManager(&mNeighbors);
        GetCOMDirector()->AddCls(cTSFamilyRelationship::kClassId, reinterpret_cast<void *>(&cTSFamilyRelationship::Create));
        mFamilyTies = Hold(cTSFamilyRelationshipArray::Create());
        mGlobals.SetUnidentified84(mFamilyTies.get());
        mBehavior = MakeBehavior(mPrimitives);
        mSystem.mRandom.Seed(1);
    }
    ~SimWorld()
    {
        mObjectTable.Clear();
        mObjects.clear();
        mBehavior.reset();
        mGlobals.SetSimulator(nullptr);
        mGlobals.SetObjectTable(nullptr);
        mGlobals.SetObjectDefTable(nullptr);
        mGlobals.SetNeighborManager(nullptr);
        mGlobals.SetUnidentified84(nullptr);
        GlobalFrameworkFace() = UnidentifiedFrameworkReference() = nullptr;
        ts2_rva_10cc288 = ts2_rva_10cc290 = ts2_rva_10f51b4 = ts2_rva_10f51a8 = ts2_rva_10f51c8 = nullptr;
    }
    SimWorld(const SimWorld &) = delete;
    SimWorld &operator=(const SimWorld &) = delete;

    // The trees and tables of an object's kind: its own, everybody's, and those it shares (group 0: none).
    static constexpr uint32_t kOwnGroup = 0x7f0d0001, kSharedGroup = 0x7f0d0002;
    static Counted<cTSBehavior> MakeBehavior(cIGZUnknown &primitives, uint32_t ownGroup = kOwnGroup,
                                             uint32_t sharedGroup = 0)
    {
        Counted<cTSBehavior> behavior = Hold(cTSBehavior::Create());
        const auto everybodys = Hold(new bhavrun::BhavFileRef(bhavrun::kGroupGlobal, "Everybody"));
        const auto own = Hold(new bhavrun::BhavFileRef(ownGroup, "Test object"));
        const auto shared = Hold(new bhavrun::BhavFileRef(sharedGroup, "Shared"));
        behavior->Init(0, &primitives, everybodys.get(), own.get(), sharedGroup ? shared.get() : nullptr);
        return behavior;
    }

    SimSelector &AddDefinition(uint32_t guid, const char *name = "")
    {
        mDefinitions.mSelectors.push_back(std::make_unique<SimSelector>(guid, name));
        return *mDefinitions.mSelectors.back();
    }
    // A new object of the definition; ids count from 1.
    SimObject &AddObject(SimSelector &definition, bool person = false)
    {
        const auto id = static_cast<uint16_t>(mObjects.size() + 1);
        mObjects.push_back(std::make_unique<SimObject>(id, mObjectTable, definition, person));
        mObjectTable.Add(*mObjects.back());
        return *mObjects.back();
    }
    SimObject &AddObject() { return AddObject(AddDefinition(0x100 + static_cast<uint32_t>(mObjects.size()))); }
    SimObject &AddPerson() { return AddObject(AddDefinition(0x200 + static_cast<uint32_t>(mObjects.size())), true); }
    SimNeighbor &AddNeighbor(int id, SimSelector &definition)
    {
        return *(mNeighbors.mNeighbors[static_cast<int16_t>(id)] =
                     std::make_unique<SimNeighbor>(static_cast<uint16_t>(id), definition));
    }

    cTSBehaviorTree &AddTree(uint16_t id, uint8_t params, uint8_t locals, const std::vector<Node> &nodes,
                             const char *name = "tree")
    {
        return *(mSystem.mTrees[id] = MakeTree(name, params, locals, nodes));
    }

    // Runs a tree to its end: "true" or "false", or the error it raised.
    std::string Call(SimObject &self, uint16_t tree, std::array<int, 4> params = {}, int stackObject = 0)
    {
        uint16_t words[8] = {};
        std::copy(params.begin(), params.end(), words);
        self.mTreeSim.ClearErrorCode();
        const bool returned = self.mTreeSim.CallTree(Behavior(), static_cast<uint32_t>(stackObject), tree, self.mId, 0,
                                                     words, 0, 0) != 0;
        if (const uint16_t error = self.mTreeSim.GetErrorCode()) {
            // An error leaves its frames for the object's reset, which these objects do not have.
            while (self.mTreeSim.GetFrameCount() > 0) self.mTreeSim.GetStack()->Pop(0, nullptr);
            char text[16];
            std::snprintf(text, sizeof text, "error 0x%x", error);
            return text;
        }
        return returned ? "true" : "false";
    }
    // Runs a tree of these nodes (four parameters, four locals).
    std::string Run(SimObject &self, const std::vector<Node> &nodes, int stackObject = 0, std::array<int, 4> params = {})
    {
        AddTree(kScratchTree, 4, 4, nodes);
        return Call(self, kScratchTree, params, stackObject);
    }
    std::string Run(SimObject &self, const Node &node, int stackObject = 0, std::array<int, 4> params = {})
    {
        return Run(self, std::vector<Node>{node}, stackObject, params);
    }

    // Puts a tree on an object's empty stack, for Tick to run.
    void Begin(SimObject &self, uint16_t tree, int param, int stackObject = 0)
    {
        // The bottom frame has no tree: the run is over when it is on top again.
        void *made = nullptr;
        self.mTreeSim.NewFrame(cTSTreeStackElem::kIidFrame, &made);
        auto *const bottom = static_cast<cTSTreeStackElem *>(made);
        bottom->SetResumeState(1);
        bottom->SetTreeId(0xffffffffu);
        bottom->SetStackObjectId(static_cast<uint32_t>(stackObject));
        self.mTreeSim.GetStack()->Push(bottom, 0, nullptr);
        bottom->Release();
        BeginMain(self, tree, {param});
    }
    // Puts a tree at the very bottom, where an object's main loop is; it must not end.
    void BeginMain(SimObject &self, uint16_t tree, std::array<int, 4> params)
    {
        uint16_t words[8] = {};
        std::copy(params.begin(), params.end(), words);
        self.mTreeSim.PushTree(Behavior(), words, tree, 0, self.mId, self.mId, 0);
    }
    // Runs the object's tree as the game does each tick: "waits" or "ends".
    static std::string Tick(SimObject &self)
    {
        for (int step = 0; step < 1000; ++step) {
            cTSTreeStackElem *const top = self.mTreeSim.GetTopFrame();
            if (top->GetTreeId() == -1) return "ends";
            if (self.mTreeSim.DoNodeAction(top, 0) != cTSTreeSim::kStepContinue) return "waits";
        }
        return "goes on";
    }

    ifaces::TreeOwner *Behavior() { return As<ifaces::TreeOwner>(mBehavior.get()); }

private:
    static constexpr uint16_t kScratchTree = 0x1fff;

    ModelGlobals mGlobals;

public:
    SimSystem mSystem;
    SimFramework mFramework;
    SimSimulator mSimulator;
    SimDefinitionTable mDefinitions;
    SimNeighborManager mNeighbors;
    SimObjectTable mObjectTable;
    Counted<cTSFamilyRelationshipArray> mFamilyTies;

private:
    bhavrun::BhavPrimitives mPrimitives;
    Counted<cTSBehavior> mBehavior;
    std::vector<std::unique_ptr<SimObject>> mObjects;
};

// ---- nodes ----

// The operands of a node, written at their offsets in the node's bytes (the engine's structures count four more: they
// start with a pointer).
class Operands {
public:
    explicit Operands(uint16_t opcode) : mNode{opcode, {}, kTrue, kFalse} {}

    Operands &Byte(size_t offset, int value)
    {
        mNode.param.mData[offset] = static_cast<uint8_t>(value);
        return *this;
    }
    Operands &Word(size_t offset, int value)
    {
        PutWord(mNode.param, offset, value);
        return *this;
    }
    Operands &Dword(size_t offset, uint32_t value)
    {
        return Word(offset, static_cast<int16_t>(value)).Word(offset + 2, static_cast<int16_t>(value >> 16));
    }
    // An operand as an owner byte and the word after it.
    Operands &OwnerThenId(size_t offset, Operand operand)
    {
        return Byte(offset, operand.owner).Word(offset + 1, operand.id);
    }
    operator Node() const { return mNode; }

private:
    Node mNode;
};

} // namespace golden
