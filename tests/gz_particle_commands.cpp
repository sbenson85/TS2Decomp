// Differential tests of the `particles` and `metaParticles` blocks, the `path` blocks inside them, and the group commands that
// name one of them inside an effect (src/gz/ParticleCommands.cpp, MetaParticleCommands.cpp) against the originals. The blocks'
// registration is in tests/gz_effect_block_registrations.cpp, the commands inside them in tests/gz_particle_children.cpp and
// gz_meta_particle_commands.cpp.
#include "gz_effect_commands_fx.h" // the vtable pairs, the group commands' world
#include "particle_script.h"

#include <algorithm>
#include <cstring>
#include <memory>

using namespace pscript;

namespace {

using effx::BlockPair;
using effx::CommandPair;
using effx::ComponentTable;

const vtpair::Entry kVtPairs[] = {
    {"cTSParticlesComponentDescription", 0xe8ece0, &ComponentTable<cTSParticlesComponentDescription, 0>},
    {"cTSParticlesComponentDescription (count)", 0xe8ed08, &ComponentTable<cTSParticlesComponentDescription, 1>},
    {"cTSMetaParticlesComponentDescription", 0xe8fb30, &ComponentTable<cTSMetaParticlesComponentDescription, 0>},
    {"cTSMetaParticlesComponentDescription (count)", 0xe8fb58, &ComponentTable<cTSMetaParticlesComponentDescription, 1>},
    BlockPair<cParticleEffectCommand>("cParticleEffectCommand"),
    BlockPair<cMetaParticleEffectCommand>("cMetaParticleEffectCommand"),
    BlockPair<cParticlePathCommand>("cParticlePathCommand"),
    BlockPair<cMetaParticlePathCommand>("cMetaParticlePathCommand"),
    CommandPair<cPathPointCommand>("cPathPointCommand"),
    CommandPair<cPathDeltaPointCommand>("cPathDeltaPointCommand"),
    CommandPair<cPathVelocityCommand>("cPathVelocityCommand"),
    CommandPair<cPathSpeedCommand>("cPathSpeedCommand"),
    CommandPair<cPathTimeCommand>("cPathTimeCommand"),
    CommandPair<cPathDeltaTimeCommand>("cPathDeltaTimeCommand"),
    CommandPair<cParticleColorCommand>("cParticleColorCommand"),
    CommandPair<cParticleAlphaCommand>("cParticleAlphaCommand"),
    CommandPair<cParticleSizeCommand>("cParticleSizeCommand"),
    CommandPair<cParticleAspectCommand>("cParticleAspectCommand"),
    CommandPair<cParticleRotateCommand>("cParticleRotateCommand"),
    CommandPair<cParticleSourceCommand>("cParticleSourceCommand"),
    CommandPair<cParticleEmitCommand>("cParticleEmitCommand"),
    CommandPair<cParticleForceCommand>("cParticleForceCommand"),
    CommandPair<cParticleAttractorCommand>("cParticleAttractorCommand"),
    CommandPair<cParticleWarpCommand>("cParticleWarpCommand"),
    CommandPair<cParticleRandomWalkCommand>("cParticleRandomWalkCommand"),
    CommandPair<cParticleStretchCommand>("cParticleStretchCommand"),
    CommandPair<cParticleLifeCommand>("cParticleLifeCommand"),
    CommandPair<cParticleRateCommand>("cParticleRateCommand"),
    CommandPair<cParticleInjectCommand>("cParticleInjectCommand"),
    CommandPair<cParticleMaintainCommand>("cParticleMaintainCommand"),
    CommandPair<cParticleMaterialCommand>("cParticleMaterialCommand"),
    CommandPair<cParticleTextureCommand>("cParticleTextureCommand"),
    CommandPair<cParticleShapeCommand>("cParticleShapeCommand"),
    CommandPair<cParticleFramesCommand>("cParticleFramesCommand"),
    CommandPair<cParticleAlignmentCommand>("cParticleAlignmentCommand"),
    CommandPair<cParticleCollideCommand>("cParticleCollideCommand"),
    CommandPair<cParticleTerrainCollideCommand>("cParticleTerrainCollideCommand"),
    CommandPair<cParticleTerrainRepelCommand>("cParticleTerrainRepelCommand"),
    CommandPair<cParticlePlaneCollisionCommand>("cParticlePlaneCollisionCommand"),
    CommandPair<cParticleDeathEffectCommand>("cParticleDeathEffectCommand"),
    CommandPair<cMetaParticleColorCommand>("cMetaParticleColorCommand"),
    CommandPair<cMetaParticleAlphaCommand>("cMetaParticleAlphaCommand"),
    CommandPair<cMetaParticleSizeCommand>("cMetaParticleSizeCommand"),
    CommandPair<cMetaParticleAspectCommand>("cMetaParticleAspectCommand"),
    CommandPair<cMetaParticleRotateCommand>("cMetaParticleRotateCommand"),
    CommandPair<cMetaParticleSourceCommand>("cMetaParticleSourceCommand"),
    CommandPair<cMetaParticleEmitCommand>("cMetaParticleEmitCommand"),
    CommandPair<cMetaParticleForceCommand>("cMetaParticleForceCommand"),
    CommandPair<cMetaParticleAttractorCommand>("cMetaParticleAttractorCommand"),
    CommandPair<cMetaParticleWarpCommand>("cMetaParticleWarpCommand"),
    CommandPair<cMetaParticleRandomWalkCommand>("cMetaParticleRandomWalkCommand"),
    CommandPair<cMetaParticleLifeCommand>("cMetaParticleLifeCommand"),
    CommandPair<cMetaParticleRateCommand>("cMetaParticleRateCommand"),
    CommandPair<cMetaParticleInjectCommand>("cMetaParticleInjectCommand"),
    CommandPair<cMetaParticleMaintainCommand>("cMetaParticleMaintainCommand"),
    CommandPair<cMetaParticleAlignmentCommand>("cMetaParticleAlignmentCommand"),
    CommandPair<cMetaParticleCollisionCommand>("cMetaParticleCollisionCommand"),
    CommandPair<cMetaParticleTerrainCollideCommand>("cMetaParticleTerrainCollideCommand"),
    CommandPair<cMetaParticleTerrainRepelCommand>("cMetaParticleTerrainRepelCommand"),
    CommandPair<cMetaParticleEffectBaseCommand>("cMetaParticleEffectBaseCommand"),
    CommandPair<cGroupParticlesCommand>("cGroupParticlesCommand"),
    CommandPair<cGroupMetaParticlesCommand>("cGroupMetaParticlesCommand"),
};
REGISTER_VT_PAIRS(kVtPairs);

// ---- the commands a block has ----------------------------------------------------------------------------------------------

uint32_t Address(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }
// An object's table as the game's. The path's six commands have two sets of tables in the game with the same slots, one for each
// block; ours have one.
uint32_t TableOf(const difftest::Context &ctx, const void *object)
{
    static constexpr std::pair<uint32_t, uint32_t> kMetaPath[] = {
        {0xe8fd68, cPathPointCommand::kVTable},    {0xe8fd94, cPathDeltaPointCommand::kVTable}, {0xe8fdc0, cPathVelocityCommand::kVTable},
        {0xe8fdec, cPathSpeedCommand::kVTable},    {0xe8fe18, cPathTimeCommand::kVTable},       {0xe8fe44, cPathDeltaTimeCommand::kVTable},
    };
    const uint32_t table = vtpair::ToGame(vtpair::WordAt(object));
    for (const auto &[meta, particles] : kMetaPath)
        if (table == Address(ctx.image.At(meta))) return Address(ctx.image.At(particles));
    return table;
}
uint32_t Offset(const void *from, const void *to) { return Address(to) - Address(from); }

// Each command by name: its class, size, parser and state, and a block's own commands.
void ListCommands(Dump &dump, const difftest::Context &ctx, const gzcmd::cBlockCommand &block)
{
    std::vector<std::pair<std::string, const void *>> commands;
    for (const auto *node = block.mCommands.head->next; node != block.mCommands.head; node = node->next)
        commands.emplace_back(std::string(node->key, node->keyLength), node->value);
    std::sort(commands.begin(), commands.end());
    dump("commands", static_cast<uint32_t>(commands.size()));
    dump("case sensitive", block.mCaseSensitive);
    for (const auto &[name, object] : commands) {
        const auto size = static_cast<uint32_t>(HeapSize(GetProcessHeap(), 0, object));
        dump("command", name);
        dump(name.c_str(), TableOf(ctx, object));
        dump(name.c_str(), size);
        if (size == sizeof(cParticleColorCommand)) {
            const auto *const command = static_cast<const cParticleColorCommand *>(object);
            dump(name.c_str(), command->mName);
            dump(name.c_str(), command->mRefCount);
            dump(name.c_str(), command->mParser == block.mParser);
            dump(name.c_str(), command->mDescription == block.mValue);
        } else if (size == sizeof(cParticlePathCommand)) {
            const auto *const path = static_cast<const cParticlePathCommand *>(object);
            dump(name.c_str(), std::string(path->mCommandName));
            dump(name.c_str(), path->mRefCount);
            dump(name.c_str(), path->mParser == block.mParser);
            dump(name.c_str(), path->mBlock == block.mValue);
            dump(name.c_str(), Offset(path, path->mValue));
            dump(name.c_str(), path->mPathState.mId);
            List(dump, path->mPathState.mPath);
            ListCommands(dump, ctx, *path);
        }
    }
}

// SetContext (slot 3) of a new block `C`; `state` as the parser gives it.
template <class C, class More> void SetContextCase(difftest::Context &ctx, uint32_t rva, void *state, uint32_t commands, More more)
{
    Dump sides[2];
    for (int ours = 0; ours < 2; ++ours) {
        Parser parser;
        const difftest::AllocationCounter counter;
        {
            C block;
            if (ours) block.SetContext(parser.Face(), state);
            else ctx.Original<void(__thiscall *)(void *, void *, void *)>(rva)(&block, parser.Face(), state);
            const difftest::NotCounted bookkeeping;
            Dump &dump = sides[ours];
            dump("the parser kept", block.mParser == parser.Face());
            dump("the commands' state", Offset(&block, block.mValue));
            more(dump, block);
            ListCommands(dump, ctx, block);
            if (block.mCommands.size != commands) ctx.Fail("%s: %u commands", ours ? "ours" : "the original", block.mCommands.size);
        }
        if (counter.Blocks()) ctx.Fail("%s: %lld heap blocks left", ours ? "ours" : "the original", counter.Blocks());
    }
    ++ctx.cases;
    if (const std::string difference = sides[0].Difference(sides[1]); !difference.empty()) ctx.Fail("%s", difference.c_str());
}
template <class C> void BlockSetContextCases(difftest::Context &ctx, uint32_t rva, uint32_t commands)
{
    alignas(8) uint8_t effects[16];
    for (void *const state : {static_cast<void *>(effects), static_cast<void *>(nullptr)})
        SetContextCase<C>(ctx, rva, state, commands, [&](Dump &dump, const C &block) { dump("the effects parser", Address(block.mState)); });
}
template <class C, class State> void PathSetContextCases(difftest::Context &ctx, uint32_t rva)
{
    State state;
    SetContextCase<C>(ctx, rva, &state, 12, [&](Dump &dump, const C &block) { dump("the block's state", block.mBlock == &state); });
}

// ---- Execute, EndBlock and the destructors of the two blocks ---------------------------------------------------------------

// The effect collection of a block's parser: one description to find, and a log of what is added.
template <class Component> struct Collection : cITSEffectsCollection {
    Dump log;
    fx::CountedRef<Component> found;

    bool QueryInterface(uint32_t, void **) override { std::abort(); }
    uint32_t AddRef() override { return 2; }
    uint32_t Release() override { return 1; }
    void Clear() override { std::abort(); }
    void Link() override { std::abort(); }
    void AddEffect(const char *, const EffectEntry *) override { std::abort(); }
    bool GetEffect(const char *, EffectEntry *) override { std::abort(); }
    uint32_t AddDescription(const char *name, cITSComponentDescription *description) override
    {
        auto *const component = static_cast<Component *>(description);
        log("AddDescription", std::string(name));
        log("its table", vtpair::ToGame(vtpair::WordAt(component)));
        log("its reference count's table", vtpair::ToGame(vtpair::WordAt(static_cast<rz::cRZRefCount *>(component))));
        log("its size", static_cast<uint32_t>(HeapSize(GetProcessHeap(), 0, component)));
        pscript::List(log, component->mDescription);
        component->AddRef();
        component->Release(); // the last reference
        return 1;
    }
    bool GetDescription(const char *name, int32_t type, cITSComponentDescription **out) override
    {
        const bool known = std::strcmp(name, "light") != 0;
        log("GetDescription", std::string(name));
        log("its type", type);
        if (!known) return false;
        *out = found.Get();
        found->AddRef();
        return true;
    }
    void AddMessageAlias(const char *, uint32_t, uint32_t) override { std::abort(); }
    void AddMessageTrigger(const EffectMessageTrigger &) override { std::abort(); }
    bool SetEffectVariant(const char *, uint32_t, const char *) override { std::abort(); }
};

// A block with contents left by an earlier one, and its effects parser: with a collection, or without one.
template <class C, class State> struct BlockCase {
    using Component = typename State::Component;
    C block;
    Collection<Component> collection;
    alignas(8) uint8_t effects[sizeof(cTSEffectsParser)] = {};
    int32_t bases[4] = {}; // its table of virtual bases (at +8): the cIBaseParser face's distance is the third

    void SetParser(cp::cIBaseParser *parser)
    {
        block.mParser = parser;
        bases[2] = static_cast<int32_t>(reinterpret_cast<uint8_t *>(parser) - (effects + 8));
        const void *const table = bases;
        std::memcpy(effects + 8, &table, sizeof table);
    }

    const void *OpenBlock() const { return &block; }
};
template <class C, class State> void Prepare(BlockCase<C, State> &state, std::mt19937 &gen)
{
    using Component = typename State::Component;
    state.collection.found.Assign(new Component);
    pscript::Prepare(state.collection.found->mDescription, gen);
    pscript::Prepare(state.block.mBlock, gen);
    pdesc::Filler{gen}("", state.block.mBlock.mName);
    if (gen() % 5) {
        const void *const collection = &state.collection;
        std::memcpy(state.effects + offsetof(cTSEffectsParser, mDescriptions), &collection, sizeof collection);
    }
    state.block.mState = reinterpret_cast<cTSEffectsParser *>(state.effects);
}
template <class C, class State> void List(Dump &dump, const BlockCase<C, State> &state)
{
    pscript::List(dump, state.block.mBlock);
    dump("mName", state.block.mBlock.mName);
    for (const auto &[name, word] : state.collection.log.Words()) dump.Add(name.c_str(), word);
    dump("the base's references", state.collection.found->mRefCount);
    pscript::List(dump, state.collection.found->mDescription);
}

template <class C, class State> void ExecuteCases(difftest::Context &ctx, uint32_t rva, const char *name)
{
    const auto original = ctx.Original<void(__thiscall *)(void *, void *)>(rva);
    for (const char *const words : {"x", "x:", "x:x", "x:x", "x;x"})
        Cases<BlockCase<C, State>>(
            ctx, {name, words},
            [=](bool ours, BlockCase<C, State> &state, cp::cIBaseParser *parser, cp::cIArguments *args) {
                state.SetParser(parser);
                if (ours) state.block.Execute(args);
                else original(&state.block, args);
            },
            {.seeds = 100});
}
template <class C, class State> void EndBlockCases(difftest::Context &ctx, uint32_t rva)
{
    const auto original = ctx.Original<void(__thiscall *)(void *)>(rva);
    Cases<BlockCase<C, State>>(
        ctx, {"end"},
        [=](bool ours, BlockCase<C, State> &state, cp::cIBaseParser *, cp::cIArguments *) {
            if (ours) state.block.EndBlock();
            else original(&state.block);
        },
        {.seeds = 200});
}

// The deleting destructor (slot 12): everything the block holds freed, and the block itself for flags & 1.
template <class C, class FillBlock> void DestructorCases(difftest::Context &ctx, uint32_t rva, FillBlock fill)
{
    using Destructor = void *(__thiscall *)(void *, uint32_t);
    for (const uint32_t seed : fuzz::Seeds(40))
        for (const uint32_t flags : {0u, 1u})
            for (int ours = 0; ours < 2; ++ours) {
                std::mt19937 gen(seed);
                const difftest::AllocationCounter counter;
                C *const block = new C;
                fill(*block, gen);
                const void *vtable;
                std::memcpy(&vtable, static_cast<const void *>(block), sizeof(vtable));
                void *table[13]; // up to slot 12, the destructor
                std::memcpy(table, vtable, sizeof(table));
                const auto destructor = ours ? reinterpret_cast<Destructor>(table[12]) : ctx.Original<Destructor>(rva);
                const bool same = destructor(block, flags) == block;
                const long long left = counter.Blocks();
                ++ctx.cases;
                if (!same || left != (flags ? 0 : 1))
                    ctx.Fail("seed %u, flags %u, %s: %lld heap blocks left, the block returned: %d", seed, flags, ours ? "ours" : "the original", left, same);
                if (!flags) ::operator delete(block);
            }
}

// ---- the path blocks -------------------------------------------------------------------------------------------------------

template <class C, class State> struct PathBlockCase {
    State state;
    C block;
    const void *OpenBlock() const { return &block; }
};
void PrepareSwitches(cParticlePathCommand &block, std::mt19937 &gen)
{
    block.mPreExtend = gen() % 2;
    block.mPostExtend = gen() % 2;
}
void PrepareSwitches(cMetaParticlePathCommand &block, std::mt19937 &gen) { block.mTractor = gen() % 2; }
void ListSwitches(Dump &dump, const cParticlePathCommand &block)
{
    dump("mPreExtend", block.mPreExtend);
    dump("mPostExtend", block.mPostExtend);
}
void ListSwitches(Dump &dump, const cMetaParticlePathCommand &block) { dump("mTractor", block.mTractor); }
template <class C, class State> void Prepare(PathBlockCase<C, State> &state, std::mt19937 &gen)
{
    pscript::Prepare(state.state, gen);
    state.block.mBlock = &state.state;
    PathWords &words = WordsOf(state.block.mPathState.mPath);
    pdesc::Filler fill{gen};
    words.positions.resize(gen() % 6 ? 2 + gen() % 3 : 1);
    for (auto &p : words.positions) fill("", p);
    words.times.assign(1, static_cast<float>(gen() % 5));
    words.ended = gen() % 12 == 0;
    PrepareSwitches(state.block, gen);
}
template <class C, class State> void List(Dump &dump, const PathBlockCase<C, State> &state)
{
    pscript::List(dump, state.state);
    pscript::List(dump, state.block.mPathState.mPath);
    ListSwitches(dump, state.block);
}
template <class C, class State> void PathExecuteCases(difftest::Context &ctx, uint32_t rva, const std::vector<Switch> &switches)
{
    const auto original = ctx.Original<void(__thiscall *)(void *, void *)>(rva);
    Cases<PathBlockCase<C, State>>(ctx, {"path", "", switches},
                                   [=](bool ours, PathBlockCase<C, State> &state, cp::cIBaseParser *parser, cp::cIArguments *args) {
                                       state.block.mParser = parser;
                                       if (ours) state.block.Execute(args);
                                       else original(&state.block, args);
                                   });
}
template <class C, class State> void PathEndBlockCases(difftest::Context &ctx, uint32_t rva)
{
    const auto original = ctx.Original<void(__thiscall *)(void *)>(rva);
    Cases<PathBlockCase<C, State>>(ctx, {"end"}, [=](bool ours, PathBlockCase<C, State> &state, cp::cIBaseParser *, cp::cIArguments *) {
        if (ours) state.block.EndBlock();
        else original(&state.block);
    });
}

void GroupWords(effx::World &w, std::mt19937 &gen) { effx::DrawArguments(w, gen, {1u}, {}, {}); }

} // namespace

DIFF_TEST(ParticleEffect_SetContext, 0xbe5b00) { BlockSetContextCases<cParticleEffectCommand>(ctx, 0xbe5b00, 32); }
DIFF_TEST(ParticleEffect_Execute, 0xbe2f30) { ExecuteCases<cParticleEffectCommand, cParticlesState>(ctx, 0xbe2f30, "particles"); }
DIFF_TEST(ParticleEffect_EndBlock, 0xbe59b0) { EndBlockCases<cParticleEffectCommand, cParticlesState>(ctx, 0xbe59b0); }
DIFF_TEST(ParticleEffect_Destructor, 0xbe2b50)
{
    DestructorCases<cParticleEffectCommand>(ctx, 0xbe2b50, [](cParticleEffectCommand &block, std::mt19937 &gen) {
        pscript::Prepare(block.mBlock, gen);
        pdesc::Filler{gen}("", block.mBlock.mName);
    });
}
DIFF_TEST(MetaParticleEffect_SetContext, 0xbefd10) { BlockSetContextCases<cMetaParticleEffectCommand>(ctx, 0xbefd10, 25); }
DIFF_TEST(MetaParticleEffect_Execute, 0xbed9e0) { ExecuteCases<cMetaParticleEffectCommand, cMetaParticlesState>(ctx, 0xbed9e0, "metaParticles"); }
DIFF_TEST(MetaParticleEffect_EndBlock, 0xbefbc0) { EndBlockCases<cMetaParticleEffectCommand, cMetaParticlesState>(ctx, 0xbefbc0); }
DIFF_TEST(MetaParticleEffect_Destructor, 0xbed360)
{
    DestructorCases<cMetaParticleEffectCommand>(ctx, 0xbed360, [](cMetaParticleEffectCommand &block, std::mt19937 &gen) {
        pscript::Prepare(block.mBlock, gen);
        pdesc::Filler{gen}("", block.mBlock.mName);
    });
}

DIFF_TEST(ParticlePath_SetContext, 0xbe6a30) { PathSetContextCases<cParticlePathCommand, cParticlesState>(ctx, 0xbe6a30); }
DIFF_TEST(ParticlePath_Execute, 0xbe3be0)
{
    PathExecuteCases<cParticlePathCommand, cParticlesState>(ctx, 0xbe3be0, {{"tractor"}, {"noSnap"}, {"preExtend"}, {"postExtend"}});
}
DIFF_TEST(ParticlePath_EndBlock, 0xbe5a90) { PathEndBlockCases<cParticlePathCommand, cParticlesState>(ctx, 0xbe5a90); }
DIFF_TEST(MetaParticlePath_SetContext, 0xbf0900) { PathSetContextCases<cMetaParticlePathCommand, cMetaParticlesState>(ctx, 0xbf0900); }
DIFF_TEST(MetaParticlePath_Execute, 0xbee8a0) { PathExecuteCases<cMetaParticlePathCommand, cMetaParticlesState>(ctx, 0xbee8a0, {{"tractor"}}); }
DIFF_TEST(MetaParticlePath_EndBlock, 0xbefca0) { PathEndBlockCases<cMetaParticlePathCommand, cMetaParticlesState>(ctx, 0xbefca0); }
// (folded: both path blocks')
DIFF_TEST(ParticlePath_Destructor, 0xbe2b80)
{
    const auto fill = [](auto &block, std::mt19937 &gen) { pscript::Prepare(block.mPathState.mPath, gen); };
    DestructorCases<cParticlePathCommand>(ctx, 0xbe2b80, fill);
    DestructorCases<cMetaParticlePathCommand>(ctx, 0xbe2b80, fill);
}

// ---- the path's commands: the same bodies in both blocks' paths ------------------------------------------------------------

DIFF_TEST(ParticlePath_Commands, 0xbe57b0)
{
    CommandCases<cPathPointCommand, PathState>(ctx, 0xbe57b0, {"position", "v"}, {.seeds = 80});
    CommandCases<cPathDeltaPointCommand, PathState>(ctx, 0xbe5730, {"deltaPosition", "v"}, {.seeds = 80});
    CommandCases<cPathVelocityCommand, PathState>(ctx, 0xbe5870, {"velocity", "v"}, {.seeds = 80});
    CommandCases<cPathSpeedCommand, PathState>(ctx, 0xbe57f0, {"speed", "f"}, {.seeds = 80});
    CommandCases<cPathTimeCommand, PathState>(ctx, 0xbe5830, {"time", "f"}, {.seeds = 80});
    CommandCases<cPathDeltaTimeCommand, PathState>(ctx, 0xbe5770, {"deltaTime", "f"}, {.seeds = 80});
}

// ---- inside an effect ------------------------------------------------------------------------------------------------------

DIFF_TEST(ParticleGroup_Particles, 0xbe2c10) { effx::GroupCases<cGroupParticlesCommand>(ctx, 0xbe2c10, 30, &GroupWords); }
DIFF_TEST(ParticleGroup_MetaParticles, 0xbed450) { effx::GroupCases<cGroupMetaParticlesCommand>(ctx, 0xbed450, 30, &GroupWords); }
DIFF_TEST(ParticleGroup_Register, 0xbe7ce0) { effx::GroupRegisterCases(ctx, 0xbe7ce0, &RegisterParticleGroupCommand); }
DIFF_TEST(MetaParticleGroup_Register, 0xbf1bb0) { effx::GroupRegisterCases(ctx, 0xbf1bb0, &RegisterMetaParticleGroupCommand); }
