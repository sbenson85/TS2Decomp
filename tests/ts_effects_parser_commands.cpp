// Differential tests for the commands on the effects parser itself (src/ts/cTSEffectsParserCommands.cpp): lines of script drawn
// from each command's grammar (tests/particle_script.h), run by the original's body and by ours on commands of our classes, on
// real effects parsers with the same contents. The parser's own interface as the commands reach it first (mParser) is a fake
// that logs; its other one is the parser itself, so a number read through the wrong one is seen. The effect collection, the
// managers, the resource and the effect it makes are fakes that log their calls in order.
//
// 0xbd0400 (select's end) is narrowed: mComponents is never empty in a compared case, 0xbd050f adds to the weight before the
// start of the null list there (a DEVIATION(ub-fix) of ours, checked on its own).
#include "gz_effect_commands_fx.h"
#include "particle_script.h"

#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceManager.h"
#include "rz/ServiceGetters.h"
#include "ts/cITSVisualEffectFull.h"
#include "ts/cTSEffectsManager.h"
#include "ts/cTSEffectsParserCommands.h"
#include "ts/cTSEffectsResource.h"

#include <algorithm>

namespace {

namespace cp = nGZCommandParser;
using pscript::Cases;
using pscript::Dump;
using pscript::Grammar;
using pscript::Options;
using pscript::Switch;

constexpr vtpair::Entry kVtPairs[] = {
    effx::CommandPair<cTextureIDCommand>("cTextureIDCommand"),
    effx::CommandPair<cModelIDCommand>("cModelIDCommand"),
    effx::CommandPair<cSoundIDCommand>("cSoundIDCommand"),
    effx::CommandPair<cBrushIDCommand>("cBrushIDCommand"),
    effx::CommandPair<cEffectIDCommand>("cEffectIDCommand"),
    effx::CommandPair<cEffectGroupIDInstanceCommand>("cEffectGroupIDInstanceCommand"),
    effx::CommandPair<cMessageTriggerCommand>("cMessageTriggerCommand"),
    effx::CommandPair<cEffectRemapCommand>("cEffectRemapCommand"),
    effx::CommandPair<cLoadResourceCommand>("cLoadResourceCommand"),
    effx::CommandPair<cTestEffectCommand>("cTestEffectCommand"),
    effx::BlockPair<cEffectGroupIDCommand>("cEffectGroupIDCommand"),
    effx::BlockPair<cEffectsResourceCommand>("cEffectsResourceCommand"),
    effx::BlockPair<cTimelineCommand>("cTimelineCommand"),
    effx::BlockPair<cGroupEffectCommand>("cGroupEffectCommand"),
    effx::CommandPair<cGroupGroupCommand>("cGroupGroupCommand"),
    effx::CommandPair<cGroupSoundCommand>("cGroupSoundCommand"),
    effx::CommandPair<cGroupBrushCommand>("cGroupBrushCommand"),
    effx::BlockPair<cGroupSelectCommand>("cGroupSelectCommand"),
    effx::BlockPair<cGroupParticleSequenceCommand>("cGroupParticleSequenceCommand"),
    effx::BlockPair<cGroupStatesCommand>("cGroupStatesCommand"),
    {"cTSSoundComponentDescription", 0xe90148, &effx::ComponentTable<cTSSoundComponentDescription, 0>},
    {"cTSSoundComponentDescription (count)", 0xe90170, &effx::ComponentTable<cTSSoundComponentDescription, 1>},
    {"cTSBrushComponentDescription", 0xe90cb0, &effx::ComponentTable<cTSBrushComponentDescription, 0>},
    {"cTSBrushComponentDescription (count)", 0xe90cd8, &effx::ComponentTable<cTSBrushComponentDescription, 1>},
};
REGISTER_VT_PAIRS(kVtPairs);

uint32_t Address(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }

// ---- the fakes -------------------------------------------------------------------------------------------------------------

// The commands' parser, whose log the other fakes write to as well: the calls in their order.
struct ScriptParser : pscript::Parser {
    const char *GetFileName() override
    {
        Note("GetFileName");
        return "effects/fire.fx";
    }
    uint32_t GetLine() override
    {
        Note("GetLine");
        return 0x80000001u;
    }
    void Note(const char *slot)
    {
        const difftest::NotCounted bookkeeping;
        log(slot, true);
    }
};
ScriptParser *gScript = nullptr; // of the side running

template <class T> void Log(const char *name, const T &value)
{
    const difftest::NotCounted bookkeeping;
    gScript->log(name, value);
}
void LogText(const char *name, const char *text)
{
    const difftest::NotCounted bookkeeping;
    gScript->log(name, std::string(text ? text : "(null)"));
}

void List(Dump &dump, const EffectComponent &c)
{
    dump("component", c.mName);
    dump("mType", c.mType);
    dump("mComponentFlags", c.mComponentFlags);
    dump("placement flags", c.mPlacement.flags);
    dump("placement scale", c.mPlacement.scale);
    dump("mMinDetail", c.mMinDetail);
    dump("mMaxDetail", c.mMaxDetail);
    for (const float f : c.mBlend) dump("mBlend", f);
    dump("mDebugValue", c.mDebugValue);
    dump("mDebugMask", c.mDebugMask);
    dump("mChoiceGroup", static_cast<uint32_t>(c.mChoiceGroup));
    dump("mChoiceWeight", static_cast<uint32_t>(c.mChoiceWeight));
    dump("mWeight", c.mWeight);
    dump("mIndex", c.mIndex);
}
void List(Dump &dump, const EffectEntry &effect)
{
    dump("mFlags", effect.mFlags);
    dump("mVariant", static_cast<uint32_t>(effect.mVariant));
    for (const uint32_t p : effect.mParams) dump("mParams", p);
    dump("components", static_cast<uint32_t>(effect.mComponents.size()));
    for (const EffectComponent &c : effect.mComponents) List(dump, c);
}
void List(Dump &dump, const cTSSoundDescription &d)
{
    dump("sound mFlags", d.mFlags);
    dump("mSound", d.mSound);
    for (const float f : {d.mRepeatPeriod, d.mDuration, d.mVolume}) dump("sound value", f);
}
void List(Dump &dump, const cTSBrushDescription &d)
{
    dump("brush mFlags", d.mFlags);
    dump("+4", d.mRate);
    dump("+8", d.mLength);
    dump("+c", d.mApplies);
    dump("+10", d.mZoom);
    dump("+14", d.mStrength);
    dump("+1c", d.mWidth);
    dump("+24", d.mLevel);
}

// Counted interfaces that log, by a number of their own.
struct Collection : cITSEffectsCollection {
    explicit Collection(uint32_t number) : id(number) {}
    uint32_t id;
    uint32_t refs = 1;
    bool hasEffect = true;

    bool QueryInterface(uint32_t, void **) override { std::abort(); }
    uint32_t AddRef() override
    {
        Log("collection AddRef", id);
        return ++refs;
    }
    uint32_t Release() override
    {
        Log("collection Release", id);
        return --refs;
    }
    void Clear() override { std::abort(); }
    void Link() override { std::abort(); }
    void AddEffect(const char *name, const EffectEntry *effect) override
    {
        LogText("AddEffect", name);
        const difftest::NotCounted bookkeeping;
        List(gScript->log, *effect);
    }
    bool GetEffect(const char *name, EffectEntry *out) override
    {
        LogText("GetEffect", name);
        Log("into", out != nullptr);
        return hasEffect;
    }
    uint32_t AddDescription(const char *name, cITSComponentDescription *description) override
    {
        LogText("AddDescription", name);
        const int32_t type = description->GetType();
        Log("its type", type);
        Log("its table", vtpair::ToGame(vtpair::WordAt(description)));
        const difftest::NotCounted bookkeeping;
        const auto describe = [](const auto *component) {
            gScript->log("its references", static_cast<uint32_t>(component->mRefCount));
            List(gScript->log, component->mDescription);
        };
        if (type == cTSSoundComponentDescription::kComponentType) describe(static_cast<const cTSSoundComponentDescription *>(description));
        else describe(static_cast<const cTSBrushComponentDescription *>(description));
        return 17;
    }
    bool GetDescription(const char *, int32_t, cITSComponentDescription **) override { std::abort(); }
    void AddMessageAlias(const char *effect, uint32_t first, uint32_t second) override
    {
        LogText("AddMessageAlias", effect);
        Log("first", first);
        Log("second", second);
    }
    void AddMessageTrigger(const EffectMessageTrigger &trigger) override
    {
        Log("AddMessageTrigger", trigger.mMessage);
        Log("effect", trigger.mEffect);
    }
    bool SetEffectVariant(const char *, uint32_t, const char *) override { std::abort(); }
};

struct Resource : cITSEffectsResource {
    uint32_t refs = 1;
    Collection contents{2}; // its own collection
    const Collection *outside = nullptr;

    bool QueryInterface(uint32_t iid, void **out) override
    {
        Log("resource QueryInterface", iid);
        *out = static_cast<cITSEffectsCollection *>(&contents);
        contents.AddRef();
        return true;
    }
    uint32_t AddRef() override
    {
        Log("resource AddRef", true);
        return ++refs;
    }
    uint32_t Release() override
    {
        Log("resource Release", true);
        return --refs;
    }
    void SetName(const char *name) override { LogText("SetName", name); }
    const char *GetName() override { std::abort(); }
    void MergeInto(cTSEffectsCollection *target) override
    {
        Log("MergeInto", static_cast<const void *>(target) == static_cast<const void *>(outside));
    }
    bool Write(cIGZOStream *) override { std::abort(); }
    bool Read(cIGZIStream *) override { std::abort(); }
    uint32_t GetClassId() override { std::abort(); }
};

// The wide interfaces: a table of their own with the slots the commands call, the others not to be called.
struct Fake {
    void *const *table;
    const char *name;
    uint32_t refs = 1;
};
[[noreturn]] void __fastcall Unasked(Fake *self, void *)
{
    std::fprintf(stderr, "effects parser commands: an unexpected slot of the %s was called\n", self->name);
    std::abort();
}
uint32_t __fastcall FakeAddRef(Fake *self, void *)
{
    LogText("AddRef", self->name);
    return ++self->refs;
}
uint32_t __fastcall FakeRelease(Fake *self, void *)
{
    LogText("Release", self->name);
    return --self->refs;
}
struct Table {
    void *slots[64];
    Table(std::initializer_list<std::pair<int, void *>> given)
    {
        for (void *&slot : slots) slot = reinterpret_cast<void *>(&Unasked);
        slots[1] = reinterpret_cast<void *>(&FakeAddRef);
        slots[2] = reinterpret_cast<void *>(&FakeRelease);
        for (const auto &[slot, code] : given) slots[slot] = code;
    }
};
template <class F> std::pair<int, void *> Slot(int slot, F *code) { return {slot, reinterpret_cast<void *>(code)}; }

// What the fakes answer, the same for both sides.
struct Answers {
    bool hasEffect, created, found, hasSegment, saved;
};
Answers gAnswers;
Fake *gEffect;  // the effect CreateVisualEffect makes
Fake *gSegment; // the segment FindSegmentWithID finds
Resource *gResource;
Fake *gResources; // the framework's resource manager, or null

// cITSEffectsManager
bool __fastcall HasEffect(Fake *, void *, const char *name)
{
    LogText("HasEffect", name);
    return gAnswers.hasEffect;
}
bool __fastcall CreateVisualEffect(Fake *, void *, const char *name, void **out)
{
    LogText("CreateVisualEffect", name);
    Log("an empty out-parameter", *out == nullptr);
    if (!gAnswers.created) return false;
    ++gEffect->refs;
    *out = gEffect;
    return true;
}
// nTSSG::cITSVisualEffectFull
void LogPlace(const char *slot, const fx::EffectsTransform *place)
{
    fx::EffectsTransform copy = *place;
    Log(slot, copy.flags);
    Log("version", static_cast<uint32_t>(copy.Version()));
    for (const auto &row : copy.m)
        for (const float f : row) Log("m", f);
    Log("scale", copy.scale);
    for (const float f : {copy.translation.x, copy.translation.y, copy.translation.z}) Log("translation", f);
}
void __fastcall UpdateInside(Fake *, void *, const fx::EffectsTransform *place) { LogPlace("UpdateInside", place); }
void __fastcall UpdateFrom(Fake *, void *, const fx::EffectsTransform *place) { LogPlace("UpdateFrom", place); }
// The target's event says that it has one value and gives three (`kValues` of them).
template <int kValues> bool __fastcall Event(Fake *, void *, uint32_t kind, const float *values, uint32_t count)
{
    Log(kValues == 1 ? "Event" : "EventAlias", kind);
    Log("count", count);
    for (int i = 0; i < kValues; ++i) Log("value", values[i]);
    return true;
}
// cIGZPersistResourceManager
void LogKey(const char *slot, const cGZPersistResourceKey &key)
{
    for (const uint32_t word : {key.type, key.group, key.instance, key.resource}) Log(slot, word);
}
uint32_t FillResource(const char *slot, const cGZPersistResourceKey &key, uint32_t iid, void **out, uint32_t flags, uint32_t reserved)
{
    LogKey(slot, key);
    Log("iid", iid);
    Log("flags", flags);
    Log("reserved", reserved);
    Log("an empty out-parameter", *out == nullptr);
    if (!gAnswers.found) return 0x100; // only the low byte says yes or no
    ++gResource->refs;
    *out = static_cast<cITSEffectsResource *>(gResource);
    return 1;
}
uint32_t __fastcall GetResource(Fake *, void *, const cGZPersistResourceKey &key, uint32_t iid, void **out, uint32_t flags, uint32_t reserved)
{
    return FillResource("GetResource", key, iid, out, flags, reserved);
}
uint32_t __fastcall GetNewResource(Fake *, void *, const cGZPersistResourceKey &key, uint32_t iid, void **out, uint32_t flags, uint32_t reserved)
{
    return FillResource("GetNewResource", key, iid, out, flags, reserved);
}
bool __fastcall SaveResource(Fake *, void *, const cGZPersistResourceKey &key, Fake *segment)
{
    LogKey("SaveResource", key);
    LogText("to", segment->name);
    return gAnswers.saved;
}
// (it may say yes and give none)
bool __fastcall FindSegmentWithID(Fake *, void *, uint32_t id, void **out)
{
    Log("FindSegmentWithID", id);
    if (gAnswers.found && gAnswers.hasSegment) {
        ++gSegment->refs;
        *out = gSegment;
    }
    return gAnswers.found;
}
// cIGZFrameWork
bool __fastcall GetSystemService(Fake *, void *, uint32_t service, uint32_t iid, void **out)
{
    Log("GetSystemService", service);
    Log("iid", iid);
    if (gResources) ++gResources->refs;
    *out = gResources;
    return gResources != nullptr;
}

const Table kManagerTable{Slot(12, &HasEffect), Slot(14, &CreateVisualEffect)};
const Table kEffectTable{Slot(9, &UpdateInside), Slot(10, &UpdateFrom), Slot(12, &Event<3>), Slot(13, &Event<1>)};
const Table kResourcesTable{Slot(3, &GetResource), Slot(7, &GetNewResource), Slot(13, &SaveResource), Slot(33, &FindSegmentWithID)};
const Table kFrameworkTable{Slot(5, &GetSystemService)};
const Table kSegmentTable{};

Fake *gFramework;
decltype(RZFramework()) __cdecl StandFramework() { return reinterpret_cast<decltype(RZFramework())>(gFramework); }

// ---- a parser with contents ------------------------------------------------------------------------------------------------

struct World {
    Collection descriptions{1};
    Resource resource;
    Fake manager{kManagerTable.slots, "effects manager"}, effect{kEffectTable.slots, "visual effect"};
    Fake resources{kResourcesTable.slots, "resource manager"}, framework{kFrameworkTable.slots, "framework"};
    Fake segment{kSegmentTable.slots, "found segment"}, target{kSegmentTable.slots, "target segment"};
    cTSEffectsParser *parser;

    World()
    {
        {
            const difftest::NotCounted bookkeeping;
            gScript = new ScriptParser;
        }
        parser = new cTSEffectsParser;
        resource.outside = &descriptions;
        gEffect = &effect;
        gSegment = &segment;
        gResource = &resource;
        gResources = &resources;
        gFramework = &framework;
    }
    World(const World &) = delete;
    ~World()
    {
        delete parser;
        const difftest::NotCounted bookkeeping;
        delete gScript;
    }
};

const char *const kNames[] = {"smoke", "Smoke", "x y", "a_much_longer_name_than_fifteen", "", "light"};
std::string Name(std::mt19937 &gen) { return kNames[gen() % std::size(kNames)]; }

void Prepare(World &world, std::mt19937 &gen)
{
    cTSEffectsParser &p = *world.parser;
    gAnswers.hasEffect = gen() % 8 != 0;
    gAnswers.created = gen() % 8 != 0;
    gAnswers.found = gen() % 6 != 0;
    gAnswers.hasSegment = gen() % 5 != 0;
    gAnswers.saved = gen() % 6 != 0;
    world.descriptions.hasEffect = gen() % 6 != 0;
    if (gen() % 8 == 0) gResources = nullptr;
    if (gen() % 12 == 0) gFramework = nullptr;
    p.SetManager(reinterpret_cast<cIGZUnknown *>(&world.manager));
    if (gen() % 5) p.SetDescriptions(&world.descriptions);
    if (gen() % 7) p.SetResourceManager(reinterpret_cast<cIGZUnknown *>(&world.resources));
    if (gen() % 2) p.SetTargetSegment(reinterpret_cast<cIGZUnknown *>(&world.target));
    for (uint32_t *const word : {&p.mResourceKey.type, &p.mResourceKey.group, &p.mResourceKey.instance, &p.mResourceKey.resource}) *word = gen();
    p.SetFlag1d0(gen() % 3 == 0 ? 0 : static_cast<uint8_t>(1 + gen() % 255));
    for (auto *const ids : {&p.mTextureIds, &p.mModelIds, &p.mSoundIds, &p.mBrushIds})
        for (uint32_t i = gen() % 4; i > 0; --i) {
            const std::string name = Name(gen);
            ids->emplace(name, gen());
        }
    p.mEffectLocation.mString = Name(gen);
    p.mEffect.mFlags = gen();
    p.mEffect.mVariant = static_cast<uint16_t>(gen());
    for (uint32_t &word : p.mEffect.mParams) word = gen();
    p.mEffect.mComponents.resize(gen() % 5);
    for (EffectComponent &c : p.mEffect.mComponents) {
        c.mName = Name(gen);
        if (gen() % 2) c.mChoiceWeight = static_cast<uint16_t>(gen());
    }
    p.mEffectGroup = gen();
    p.mSelectCount = gen() % 4;
    p.mSelectGroup = gen() % 2 ? p.mSelectCount : 0;
    p.mSelectStart = gen() % (static_cast<uint32_t>(p.mEffect.mComponents.size()) + 1);
    p.mChainFollowers = static_cast<uint8_t>(gen() % 3);
    p.mAttachEvents = static_cast<uint8_t>(gen() % 3);
    p.mGameTime = static_cast<uint8_t>(gen() % 3);
    p.mRealTime = static_cast<uint8_t>(gen() % 3);
    for (uint32_t i = gen() % 4; i > 0; --i) {
        const std::string name = Name(gen);
        EffectRemap remap{};
        remap.mPriority = static_cast<int32_t>(gen());
        if (gen() % 2) remap.mNewName = Name(gen);
        p.mRemaps.emplace(name, remap);
    }
    p.mTestEffectStarts.assign(gen() % 3, 5);
}

void List(Dump &dump, const World &world)
{
    const cTSEffectsParser &p = *world.parser;
    for (const auto *const ids : {&p.mTextureIds, &p.mModelIds, &p.mSoundIds, &p.mBrushIds}) {
        dump("ids", static_cast<uint32_t>(ids->size()));
        for (const auto &[name, id] : *ids) {
            dump("name", name);
            dump("id", id);
        }
    }
    const cITSEffectsCollection *const collection = p.mDescriptions.Get();
    dump("the collection is the outer one", collection == &world.descriptions);
    dump("the collection is the resource's", collection == &world.resource.contents);
    dump("the open resource", p.mOpenResource.Get() == &world.resource);
    for (const uint32_t word : {p.mResourceKey.type, p.mResourceKey.group, p.mResourceKey.instance, p.mResourceKey.resource})
        dump("mResourceKey", word);
    dump("mEffectName", p.mEffectName.mString);
    List(dump, p.mEffect);
    dump("mEffectLocation", p.mEffectLocation.mString);
    dump("mEffectGroup", p.mEffectGroup);
    dump("mSelectGroup", p.mSelectGroup);
    dump("mSelectCount", p.mSelectCount);
    dump("mSelectStart", p.mSelectStart);
    dump("mChainFollowers", p.mChainFollowers);
    dump("mAttachEvents", p.mAttachEvents);
    dump("mGameTime", p.mGameTime);
    dump("mRealTime", p.mRealTime);
    for (const auto &[name, remap] : p.mRemaps) {
        dump("remap", name);
        dump("mPriority", remap.mPriority);
        dump("mNewName", remap.mNewName);
        dump("mUsed", remap.mUsed);
    }
    for (const auto &[key, location] : p.mLocations) {
        dump("location of", key);
        dump("location", location);
    }
    for (const auto &effect : p.mTestEffects) dump("test effect", static_cast<const void *>(effect.Get()) == &world.effect);
    dump("mTestEffectStarts", p.mTestEffectStarts);
    dump("open blocks", static_cast<uint32_t>(p.mOpenBlocks.size()));
    for (const Fake *const fake : {&world.manager, &world.effect, &world.resources, &world.framework, &world.segment, &world.target})
        dump(fake->name, fake->refs);
    dump("the collection's references", world.descriptions.refs);
    dump("the resource's references", world.resource.refs);
    dump("its collection's references", world.resource.contents.refs);
    for (const auto &[name, word] : gScript->log.Words()) dump.Add(name.c_str(), word);
}

using ExecuteFn = void(__thiscall *)(void *, void *);
using EndBlockFn = void(__thiscall *)(void *);

// A plain command's Execute.
template <class C> void Commands(difftest::Context &ctx, uint32_t rva, const Grammar &grammar, const Options &options = {})
{
    const auto original = ctx.Original<ExecuteFn>(rva);
    Cases<World>(
        ctx, grammar,
        [original](bool ours, World &world, cp::cIBaseParser *, cp::cIArguments *args) {
            C command("command");
            command.mParser = gScript->Face();
            command.mState = world.parser;
            if (ours) command.Execute(args);
            else original(&command, args);
        },
        options);
}

// What a block keeps for its end.
void ListBlock(const gzcmd::cBlockCommandT &) {}
void ListBlock(const cTimelineCommand &block)
{
    Log("mOuterRealTime", block.mOuterRealTime);
    Log("mOuterGameTime", block.mOuterGameTime);
}
void ListBlock(const cEffectsResourceCommand &block) { Log("mOuterDescriptions", block.mOuterDescriptions.Get() != nullptr); }

// A block's Execute, after `before(world)`.
template <class C, class Before>
void BlockExecutes(difftest::Context &ctx, uint32_t rva, const Grammar &grammar, Before before, const Options &options = {})
{
    const auto original = ctx.Original<ExecuteFn>(rva);
    Cases<World>(
        ctx, grammar,
        [original, before](bool ours, World &world, cp::cIBaseParser *, cp::cIArguments *args) {
            C block;
            block.mParser = gScript->Face();
            gScript->openBlock = static_cast<cp::cIBlockCommand *>(&block);
            block.mState = world.parser;
            before(world);
            if (ours) block.Execute(args);
            else original(&block, args);
            if (!world.parser->mOpenBlocks.empty()) Log("the open block", world.parser->mOpenBlocks.back() == &block);
            ListBlock(block);
        },
        options);
}
template <class C> void BlockExecutes(difftest::Context &ctx, uint32_t rva, const Grammar &grammar)
{
    BlockExecutes<C>(ctx, rva, grammar, [](World &) {});
}
// A block's end, after `before(world, block)`, which may leave the case out.
template <class C, class Before> void EndBlocks(difftest::Context &ctx, uint32_t rva, Before before)
{
    const auto original = ctx.Original<EndBlockFn>(rva);
    Cases<World>(ctx, {"end"}, [original, before](bool ours, World &world, cp::cIBaseParser *, cp::cIArguments *) {
        C block;
        block.mParser = gScript->Face();
        block.mState = world.parser;
        if (!before(world, block)) return;
        if (ours) block.EndBlock();
        else original(&block);
        ListBlock(block);
    });
}

// timeline's names (unset in the harness's image).
struct TimelineNames {
    using Entries = std::vector<cp::EnumEntry>;
    Entries *const entries;
    explicit TimelineNames(difftest::Context &ctx) : entries(ctx.image.At<Entries>(0x10fc874))
    {
        new (entries) Entries{{"a", 0}, {"bb", 1}, {"ccc", 2}, {"dddd", 0x100}};
    }
    ~TimelineNames()
    {
        std::destroy_at(entries);
        std::memset(static_cast<void *>(entries), 0, sizeof(Entries));
    }
    TimelineNames(const TimelineNames &) = delete;
};

// ---- the commands of a block -----------------------------------------------------------------------------------------------

// SetContext (slot 3) of a new block: the commands it has, in the order it was given them.
template <class C> void SetContextCases(difftest::Context &ctx, uint32_t rva, uint32_t count)
{
    alignas(8) uint8_t effects[16];
    for (void *const state : {static_cast<void *>(effects), static_cast<void *>(nullptr)}) {
        Dump sides[2];
        for (int ours = 0; ours < 2; ++ours) {
            pscript::Parser parser;
            const difftest::AllocationCounter counter;
            {
                C block;
                if (ours) block.SetContext(parser.Face(), state);
                else ctx.Original<void(__thiscall *)(void *, void *, void *)>(rva)(&block, parser.Face(), state);
                const difftest::NotCounted bookkeeping;
                Dump &dump = sides[ours];
                dump("the parser kept", block.mParser == parser.Face());
                dump("the effects parser", Address(block.mState));
                dump("the commands' state", Address(block.mValue));
                std::vector<std::pair<std::string, cp::cICommand *>> commands;
                for (const auto *node = block.mCommands.head->next; node != block.mCommands.head; node = node->next)
                    commands.emplace_back(std::string(node->key, node->keyLength), static_cast<cp::cICommand *>(node->value));
                for (const auto &[name, command] : commands) {
                    const auto size = static_cast<uint32_t>(HeapSize(GetProcessHeap(), 0, command));
                    const auto *const words = reinterpret_cast<const uint32_t *>(command);
                    dump("command", name);
                    dump(name.c_str(), std::string(command->GetName()));
                    dump(name.c_str(), vtpair::ToGame(vtpair::WordAt(command)));
                    dump(name.c_str(), size);
                    dump(name.c_str(), words[1] == Address(parser.Face()));
                    dump(name.c_str(), words[2]);
                    dump(name.c_str(), words[size == sizeof(cTSEffectsGroupCommand) ? 3 : 0x10] == Address(state));
                }
                if (commands.size() != count) ctx.Fail("%s: %zu commands", ours ? "ours" : "the original", commands.size());
            }
            if (counter.Blocks()) ctx.Fail("%s: %lld heap blocks left", ours ? "ours" : "the original", counter.Blocks());
        }
        ++ctx.cases;
        if (const std::string difference = sides[0].Difference(sides[1]); !difference.empty()) ctx.Fail("%s", difference.c_str());
    }
}

} // namespace

// ==== the lookups and messages ==============================================================================================

DIFF_TEST(EffectsParserCommand_TextureID, 0xbcf630) { Commands<cTextureIDCommand>(ctx, 0xbcf630, {"textureID", "sn"}); }
DIFF_TEST(EffectsParserCommand_ModelID, 0xbcef80) { Commands<cModelIDCommand>(ctx, 0xbcef80, {"modelID", "sn"}); }
DIFF_TEST(EffectsParserCommand_SoundID, 0xbcf080)
{
    Commands<cSoundIDCommand>(ctx, 0xbcf080, {"soundID", "sn"});
    Commands<cSoundIDCommand>(ctx, 0xbcf080, {"soundID SMOKE 0xBEEF", ""}, {.seeds = 40});
}
DIFF_TEST(EffectsParserCommand_BrushID, 0xbcddc0)
{
    Commands<cBrushIDCommand>(ctx, 0xbcddc0, {"brushID", "sn"});
    Commands<cBrushIDCommand>(ctx, 0xbcddc0, {"brushID SMOKE", "n"}, {.seeds = 40});
}
DIFF_TEST(EffectsParserCommand_EffectID, 0xbce010)
{
    Commands<cEffectIDCommand>(ctx, 0xbce010, {"effectID", "nns"});
    Commands<cEffectIDCommand>(ctx, 0xbce010, {"effectID 1 2 SMOKE", ""}, {.seeds = 40});
}
DIFF_TEST(EffectsParserCommand_Instance, 0xbcdf00)
{
    Commands<cEffectGroupIDInstanceCommand>(ctx, 0xbcdf00, {"instance", "ns"});
    Commands<cEffectGroupIDInstanceCommand>(ctx, 0xbcdf00, {"instance 1 SMOKE", ""}, {.seeds = 40});
}
DIFF_TEST(EffectsParserCommand_MessageTrigger, 0xbcee90)
{
    Commands<cMessageTriggerCommand>(ctx, 0xbcee90, {"messageTrigger", "ns"});
    Commands<cMessageTriggerCommand>(ctx, 0xbcee90, {"messageTrigger 1 SMOKE", ""}, {.seeds = 40});
}
// (A switch it doesn't know stays in the list behind its words.)
DIFF_TEST(EffectsParserCommand_SetPriority, 0xbce130)
{
    Commands<cEffectRemapCommand>(ctx, 0xbce130, {"setPriority", "sns?", {{"later"}}});
    Commands<cEffectRemapCommand>(ctx, 0xbce130, {"setPriority SMOKE 2 LIGHT", ""}, {.seeds = 40});
}
DIFF_TEST(EffectsParserCommand_LoadResource, 0xbced80)
{
    const shape::StandIn framework{0x14323fu, &RZFramework, &StandFramework};
    Commands<cLoadResourceCommand>(ctx, 0xbced80, {"loadResource", "n"});
}
// With a position of three values, one of one to three, and without one.
DIFF_TEST(EffectsParserCommand_TestEffect, 0xbcf180)
{
    const std::vector<Switch> switches = {{"sourceScale", "f"}, {"scale", "f"}, {"trans", "v"}, {"speed", "f"}, {"target", "v"}, {"hard"}};
    for (const char *const words : {"sv", "sd", "s"}) Commands<cTestEffectCommand>(ctx, 0xbcf180, {"testEffect", words, switches});
}

// ==== the blocks ============================================================================================================

DIFF_TEST(EffectsParserBlock_GroupSetContext, 0xbd0570) { SetContextCases<cEffectGroupIDCommand>(ctx, 0xbd0570, 1); }
DIFF_TEST(EffectsParserBlock_GroupExecute, 0xbcdec0) { BlockExecutes<cEffectGroupIDCommand>(ctx, 0xbcdec0, {"effectGroup", "n"}); }

DIFF_TEST(EffectsParserBlock_ResourceExecute, 0xbce380)
{
    uint32_t nested = 0;
    for (const char *const words : {"ns", "nns"})
        BlockExecutes<cEffectsResourceCommand>(ctx, 0xbce380, {"resource", words}, [&nested](World &world) {
            if (gAnswers.hasEffect) return; // one in eight has a resource open
            world.parser->mOpenResource = &world.resource;
            ++nested;
        });
    fuzz::RequireOccurred(ctx, "a resource in another", nested);
}
DIFF_TEST(EffectsParserBlock_ResourceEnd, 0xbd0080)
{
    EndBlocks<cEffectsResourceCommand>(ctx, 0xbd0080, [](World &world, cEffectsResourceCommand &block) {
        if (gAnswers.created) world.parser->mOpenResource = &world.resource;
        if (gAnswers.hasEffect) block.mOuterDescriptions.Assign(&world.resource.contents);
        return true;
    });
}
DIFF_TEST(EffectsParserBlock_ResourceDestructor, 0xbcd780)
{
    using Destructor = void *(__thiscall *)(void *, uint32_t);
    for (const bool held : {false, true})
        for (const uint32_t flags : {0u, 1u, 2u, 3u}) {
            Dump sides[2];
            for (int ours = 0; ours < 2; ++ours) {
                const World world;
                Collection outer{7};
                const difftest::AllocationCounter counter;
                auto *const block = new cEffectsResourceCommand;
                if (held) block->mOuterDescriptions.Assign(&outer);
                const void *const *table;
                std::memcpy(&table, static_cast<const void *>(block), sizeof table);
                const auto destructor = ours ? reinterpret_cast<Destructor>(const_cast<void *>(table[12])) : ctx.Original<Destructor>(0xbcd780);
                const bool same = destructor(block, flags) == block;
                const auto left = static_cast<int32_t>(counter.Blocks());
                const difftest::NotCounted bookkeeping;
                sides[ours]("the block returned", same);
                sides[ours]("blocks left", left);
                for (const auto &[name, word] : gScript->log.Words()) sides[ours].Add(name.c_str(), word);
                if (!(flags & 1)) ::operator delete(block);
            }
            ++ctx.cases;
            if (const std::string difference = sides[0].Difference(sides[1]); !difference.empty())
                ctx.Fail("held %d flags %u: %s", held, flags, difference.c_str());
        }
}

DIFF_TEST(EffectsParserBlock_TimelineExecute, 0xbcf730)
{
    const TimelineNames names(ctx);
    BlockExecutes<cTimelineCommand>(ctx, 0xbcf730, {"timeline", "e"});
}
DIFF_TEST(EffectsParserBlock_TimelineEnd, 0xbd0530)
{
    EndBlocks<cTimelineCommand>(ctx, 0xbd0530, [](World &world, cTimelineCommand &block) {
        block.mOuterRealTime = static_cast<uint8_t>(world.parser->mResourceKey.type); // (drawn)
        block.mOuterGameTime = static_cast<uint8_t>(world.parser->mResourceKey.group);
        return true;
    });
}

DIFF_TEST(EffectsParserBlock_EffectSetContext, 0xbd0630) { SetContextCases<cGroupEffectCommand>(ctx, 0xbd0630, 16); }
DIFF_TEST(EffectsParserBlock_EffectExecute, 0xbce550)
{
    const std::vector<Switch> switches = {
        {"notify", "nn?"},      {"priority", "n"},  {"viewRelative"}, {"cameraFacing"}, {"cameraAttached"}, {"noAutoStop"},
        {"hardStop"},           {"noPropagate"},    {"ignoreParams"}, {"applyCursor"},  {"rigid"},          {"ignoreScale"},
        {"ignoreOrientation"},  {"orientZPole"},    {"detach"},       {"gameTime"},     {"realTime"},       {"clampScreenSize", "ff"},
        {"noSmoothClamp"},
    };
    uint32_t nested = 0, remapped = 0;
    BlockExecutes<cGroupEffectCommand>(
        ctx, 0xbce550, {"effect", "s", switches},
        [&](World &world) {
            remapped += world.parser->mRemaps.count("smoke") != 0;
            if (gAnswers.created) return; // one in eight has an effect open
            world.parser->mEffectName.mString = "open";
            ++nested;
        },
        {.seeds = 2000});
    fuzz::RequireOccurred(ctx, "an effect in another", nested);
    fuzz::RequireOccurred(ctx, "an effect setPriority named", remapped);
}
DIFF_TEST(EffectsParserBlock_EffectEnd, 0xbd01d0)
{
    EndBlocks<cGroupEffectCommand>(ctx, 0xbd01d0, [](World &world, cGroupEffectCommand &) {
        cTSEffectsParser &p = *world.parser;
        p.mEffectName.mString = kNames[p.mEffectGroup % std::size(kNames)];
        if (p.mEffectGroup % 5 < 2) p.mLocations["smoke:" + std::to_string(p.mEffect.mVariant)] = "before";
        return true;
    });
}

// ==== inside an effect ======================================================================================================

namespace {

// Some of what every component takes (cTSEffectsParser::ParseComponent) after a command's own.
std::vector<Switch> WithComponent(std::vector<Switch> own)
{
    for (const Switch &s : {Switch{"prob", "u"}, Switch{"lod", "n"}, Switch{"ignoreLength"}, Switch{"flag", "nn"}}) own.push_back(s);
    return own;
}

} // namespace

DIFF_TEST(EffectsParserGroup_VisualEffect, 0xbceb50)
{
    Commands<cGroupGroupCommand>(ctx, 0xbceb50, {"visualEffect", "s", WithComponent({})}, {.seeds = 800});
}
DIFF_TEST(EffectsParserGroup_Sound, 0xbf21a0)
{
    const std::vector<Switch> switches = WithComponent({{"locationUpdateRate", "f"}, {"length", "f"}, {"volume", "f"}, {"virtualize"}});
    Commands<cGroupSoundCommand>(ctx, 0xbf21a0, {"soundEffect -name smoke", "", switches}, {.seeds = 1000});
    Commands<cGroupSoundCommand>(ctx, 0xbf21a0, {"soundEffect -name LIGHT", ""}, {.seeds = 100});
    Commands<cGroupSoundCommand>(ctx, 0xbf21a0, {"soundEffect", "", {{"name", "s"}, {"length", "f"}}});
}
DIFF_TEST(EffectsParserGroup_Brush, 0xbf8650)
{
    const std::vector<Switch> switches =
        WithComponent({{"rate", "f"}, {"apply", "f"}, {"length", "f"}, {"zoom", "n"}, {"strength", "ff?"}, {"width", "ff?"}, {"level", "f"}});
    Commands<cGroupBrushCommand>(ctx, 0xbf8650, {"brushEffect -name smoke", "", switches}, {.seeds = 1500});
    Commands<cGroupBrushCommand>(ctx, 0xbf8650, {"brushEffect", "", {{"name", "s"}, {"rate", "f"}}});
}
DIFF_TEST(EffectsParserGroup_RegisterSound, 0xbf2650) { effx::GroupRegisterCases(ctx, 0xbf2650, &RegisterSoundGroupCommand); }
DIFF_TEST(EffectsParserGroup_RegisterBrush, 0xbf8a50) { effx::GroupRegisterCases(ctx, 0xbf8a50, &RegisterBrushGroupCommand); }

DIFF_TEST(EffectsParserGroup_SelectExecute, 0xbcece0) { BlockExecutes<cGroupSelectCommand>(ctx, 0xbcece0, {"select"}); }
// An effect with no component at all is ours alone: the original (0xbd050f) writes before the start of its null list.
DIFF_TEST(EffectsParserGroup_SelectEnd, 0xbd0400)
{
    uint32_t empty = 0, shared = 0;
    EndBlocks<cGroupSelectCommand>(ctx, 0xbd0400, [&](World &world, cGroupSelectCommand &) {
        const std::vector<EffectComponent> &components = world.parser->mEffect.mComponents;
        for (size_t i = world.parser->mSelectStart; i < components.size(); ++i) shared += components[i].mChoiceWeight == 0;
        if (components.empty()) return false;
        empty += world.parser->mSelectStart == components.size();
        return true;
    });
    fuzz::RequireOccurred(ctx, "an empty select", empty);
    fuzz::RequireOccurred(ctx, "a component without a weight", shared);

    const World world;
    world.parser->mSelectGroup = 1;
    world.parser->mSelectStart = 0;
    cGroupSelectCommand block;
    block.mState = world.parser;
    block.EndBlock();
    if (world.parser->mSelectGroup != 0 || !world.parser->mEffect.mComponents.empty()) ctx.Fail("a select in an effect without components");
}
DIFF_TEST(EffectsParserGroup_SequenceExecute, 0xbcecb0)
{
    BlockExecutes<cGroupParticleSequenceCommand>(ctx, 0xbcecb0, {"particleSequence"});
}
DIFF_TEST(EffectsParserGroup_SequenceEnd, 0xbd03f0)
{
    EndBlocks<cGroupParticleSequenceCommand>(ctx, 0xbd03f0, [](World &, cGroupParticleSequenceCommand &) { return true; });
}
DIFF_TEST(EffectsParserGroup_StatesExecute, 0xbced50) { BlockExecutes<cGroupStatesCommand>(ctx, 0xbced50, {"states"}); }
DIFF_TEST(EffectsParserGroup_StatesEnd, 0xbd0520)
{
    EndBlocks<cGroupStatesCommand>(ctx, 0xbd0520, [](World &, cGroupStatesCommand &) { return true; });
}

// ==== the values ============================================================================================================

// 0xaf7000 (cdecl): a whole number in a range, or an error that names both.
DIFF_TEST(CommandParser_EvalIntInRange, 0xaf7000)
{
    using Fn = int32_t(__cdecl *)(cp::cIBaseParser *, const char *, int32_t, int32_t);
    const auto original = ctx.Original<Fn>(0xaf7000);
    const int32_t ranges[][2] = {{1, 5}, {0, 0}, {-3, 4}, {5, 1}, {INT32_MIN, INT32_MAX}};
    for (const char *const text : {"-4", "-3", "0", "1", "3", "4", "5", "6", "-2147483648", "2147483647"})
        for (const auto &[least, most] : ranges) {
            Dump sides[2];
            for (int ours = 0; ours < 2; ++ours) {
                pscript::Parser parser;
                const Fn run = ours ? &cp::EvalIntInRange : original;
                pscript::Guarded(sides[ours], [&] { sides[ours]("result", run(parser.Face(), text, least, most)); });
                for (const auto &[name, word] : parser.log.Words()) sides[ours].Add(name.c_str(), word);
            }
            ++ctx.cases;
            if (const std::string difference = sides[0].Difference(sides[1]); !difference.empty())
                ctx.Fail("%s in %d..%d: %s", text, least, most, difference.c_str());
        }
}

// 0xbcd250: a pair of setPriority's map destroyed (its two strings freed).
DIFF_TEST(EffectsParser_RemapDestructor, 0xbcd250)
{
    using Entry = std::pair<const std::string, EffectRemap>;
    const auto original = ctx.Original<void(__thiscall *)(void *)>(0xbcd250);
    const std::string texts[] = {"", "fifteen letters", "a name too long to stay inside the string", std::string(5000, 'x')};
    for (const std::string &name : texts)
        for (const std::string &newName : texts) {
            size_t sizes[2][4], counts[2];
            for (int ours = 0; ours < 2; ++ours) {
                alignas(Entry) uint8_t memory[sizeof(Entry)];
                auto *const entry = new (memory) Entry(name, EffectRemap{3, newName, true});
                difftest::FreeRecorder frees;
                if (ours) std::destroy_at(entry);
                else original(entry);
                frees.Stop();
                counts[ours] = frees.SortedSizes(sizes[ours], 4);
            }
            ++ctx.cases;
            if (counts[0] != counts[1] || !std::equal(sizes[0], sizes[0] + counts[0], sizes[1]))
                ctx.Fail("%zu and %zu characters", name.size(), newName.size());
        }
}
